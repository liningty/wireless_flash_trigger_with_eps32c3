package com.yinshanqi.remote;

import android.Manifest;
import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothManager;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Matrix;
import android.graphics.RectF;
import android.graphics.SurfaceTexture;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Size;
import android.view.Surface;
import android.view.TextureView;
import android.view.WindowInsets;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

public final class MainActivity extends Activity {
    private static final int BLUETOOTH_PERMISSION = 1, CAMERA_PERMISSION = 2, ENABLE_BLUETOOTH = 3;
    private static final int BASE = 0xff0e1a20, PANEL = 0xff192d33, ACTION = 0xff29434a;
    private static final int WHITE = 0xfff0fbf7, MUTED = 0xffafc6c7, MINT = 0xffa7f3d0;
    private static final long FLASH_DELAY_NS = 40_000_000L;
    private static final long LAST_SEND_NS = 140_000_000L;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private BluetoothAdapter adapter;
    private FlashBridge bridge;
    private Button connect, fire, openCamera, shoot;
    private TextView connectionState, photoState, photoFlash;
    private String bleMessage = "未连接";
    private PhotoCamera camera;
    private TextureView viewfinder;
    private Size previewSize;
    private int previewRotation;
    private boolean foreground;
    private boolean cameraReady;
    private boolean captureArmed;
    private int cameraPage;

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        getWindow().setDecorFitsSystemWindows(false);
        BluetoothManager bluetooth = getSystemService(BluetoothManager.class);
        adapter = bluetooth == null ? null : bluetooth.getAdapter();
        if (adapter != null) bridge = new FlashBridge(this, adapter, ui, this::bleChanged);
        else bleMessage = "手机蓝牙不可用";
        showRemote();
    }

    private void showRemote() {
        cameraPage++;
        captureArmed = false;
        if (camera != null) {
            camera.release();
            camera = null;
            viewfinder = null;
        }
        LinearLayout root = screen();
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        LinearLayout content = column();
        content.setPadding(dp(22), dp(24), dp(22), dp(24));
        scroll.addView(content);
        root.addView(scroll, new LinearLayout.LayoutParams(-1, -1));
        add(content, label("无线试闪", 34, WHITE, true), 0);

        LinearLayout card = column();
        card.setPadding(dp(18), dp(16), dp(18), dp(15));
        card.setBackground(surface(PANEL, 20));
        add(card, label("ESP32-S3 蓝牙引闪器", 17, WHITE, true), 0);
        connectionState = label(bleMessage, 14, MUTED, false);
        connectionState.setAccessibilityLiveRegion(TextView.ACCESSIBILITY_LIVE_REGION_POLITE);
        add(card, connectionState, 7);
        add(content, card, 18);

        connect = button("连接蓝牙", false);
        connect.setOnClickListener(v -> connectOrDisconnect());
        add(content, connect, 12);
        fire = button("试闪", true);
        fire.setTextSize(23);
        fire.setMinimumHeight(dp(80));
        fire.setOnClickListener(v -> { if (bridge != null) bridge.fire(); });
        add(content, fire, 15);
        openCamera = button("拍照联动", false);
        openCamera.setOnClickListener(v -> requestCamera());
        add(content, openCamera, 15);
        add(content, label("频道、分组和档位在 C3 上设置", 13, MUTED, false), 13);
        setContentView(root);
        bleChanged(null);
    }

    private void showCamera() {
        final int page = ++cameraPage;
        final LinearLayout root = screen();
        final LinearLayout content = column();
        content.setPadding(dp(20), dp(12), dp(20), dp(12));
        root.addView(content, new LinearLayout.LayoutParams(-1, -1));
        Button back = button("返回试闪", false);
        back.setOnClickListener(v -> showRemote());
        add(content, back, 0);
        add(content, label("联动相机", 23, WHITE, true), 9);

        viewfinder = new TextureView(this);
        previewSize = null;
        LinearLayout.LayoutParams preview = new LinearLayout.LayoutParams(-1, 0, 1);
        preview.topMargin = dp(9);
        content.addView(viewfinder, preview);

        photoState = label("正在打开相机", 14, WHITE, true);
        photoFlash = label("使用后置相机 · 1/5 秒", 13, MUTED, false);
        photoState.setAccessibilityLiveRegion(TextView.ACCESSIBILITY_LIVE_REGION_POLITE);
        add(content, photoState, 10);
        add(content, photoFlash, 4);
        shoot = button("拍照并引闪", true);
        shoot.setOnClickListener(v -> {
            if (cameraReady && bridge.verified() && bridge.canFire()) {
                cameraReady = false;
                captureArmed = true;
                shoot.setEnabled(false);
                photoFlash.setText("等待曝光开始");
                camera.capture();
            }
        });
        add(content, shoot, 9);
        cameraReady = false;
        shoot.setEnabled(false);

        camera = new PhotoCamera(this, new PhotoCamera.Listener() {
            @Override public void previewFormat(Size size, int rotation) {
                ui.post(() -> {
                    if (page != cameraPage || viewfinder == null) return;
                    previewSize = size;
                    previewRotation = rotation;
                    fitPreview(viewfinder.getWidth(), viewfinder.getHeight());
                });
            }

            @Override public void state(boolean ready, boolean takingPhoto, String status) {
                ui.post(() -> {
                    if (page != cameraPage || camera == null) return;
                    cameraReady = ready;
                    if (!takingPhoto) captureArmed = false;
                    photoState.setText(status);
                    refreshShoot();
                });
            }

            @Override public void exposureStarted(long timestamp, boolean fromSensorClock) {
                ui.post(() -> scheduleFlash(page, timestamp, fromSensorClock));
            }
        });
        viewfinder.setSurfaceTextureListener(new TextureView.SurfaceTextureListener() {
            @Override public void onSurfaceTextureAvailable(SurfaceTexture surface, int w, int h) {
                if (page == cameraPage && foreground) camera.open(surface, displayDegrees());
            }
            @Override public void onSurfaceTextureSizeChanged(SurfaceTexture surface, int w, int h) {
                if (page == cameraPage) fitPreview(w, h);
            }
            @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture surface) {
                if (page == cameraPage && camera != null) camera.stop();
                return true;
            }
            @Override public void onSurfaceTextureUpdated(SurfaceTexture surface) { }
        });
        setContentView(root);
    }

    private void fitPreview(int width, int height) {
        if (previewSize == null || width <= 0 || height <= 0) return;
        float bufferWidth = previewSize.getWidth(), bufferHeight = previewSize.getHeight();
        boolean quarterTurn = previewRotation % 180 != 0;
        float scale = Math.min(width / (quarterTurn ? bufferHeight : bufferWidth),
            height / (quarterTurn ? bufferWidth : bufferHeight));
        float cx = width / 2f, cy = height / 2f;
        float halfWidth = scale * bufferWidth / 2f, halfHeight = scale * bufferHeight / 2f;
        Matrix transform = new Matrix();
        transform.setRectToRect(new RectF(0, 0, width, height),
            new RectF(cx - halfWidth, cy - halfHeight, cx + halfWidth, cy + halfHeight), Matrix.ScaleToFit.FILL);
        transform.postRotate(previewRotation, cx, cy);
        viewfinder.setTransform(transform);
    }

    private void scheduleFlash(int page, long timestamp, boolean fromSensorClock) {
        if (!foreground || page != cameraPage || camera == null || !captureArmed) return;
        long remaining = timestamp + FLASH_DELAY_NS - SystemClock.elapsedRealtimeNanos();
        ui.postDelayed(() -> {
            if (!foreground || page != cameraPage || camera == null || !captureArmed) return;
            captureArmed = false;
            if (SystemClock.elapsedRealtimeNanos() - timestamp > LAST_SEND_NS) {
                photoFlash.setText("曝光事件到达太晚，本张跳过引闪");
                return;
            }
            if (!bridge.verified() || !bridge.fire()) {
                photoFlash.setText("本张引闪未能发送");
            } else if (!fromSensorClock) {
                photoFlash.setText("试闪已排队 · 以相机回调估算时刻");
            }
        }, Math.max(0, (remaining + 999_999L) / 1_000_000L));
    }

    private void requestCamera() {
        if (bridge == null || !bridge.verified()) {
            Toast.makeText(this, "先连接蓝牙并试闪一次，确认配对", Toast.LENGTH_SHORT).show();
        } else if (checkSelfPermission(Manifest.permission.CAMERA) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.CAMERA}, CAMERA_PERMISSION);
        } else {
            showCamera();
        }
    }

    private void connectOrDisconnect() {
        if (bridge == null) return;
        if (bridge.active()) {
            bridge.finish("未连接");
            return;
        }
        if (checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) != PackageManager.PERMISSION_GRANTED ||
            checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.BLUETOOTH_SCAN,
                                            Manifest.permission.BLUETOOTH_CONNECT}, BLUETOOTH_PERMISSION);
        } else if (!adapter.isEnabled()) {
            startActivityForResult(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE), ENABLE_BLUETOOTH);
        } else {
            bridge.scan();
        }
    }

    @Override public void onRequestPermissionsResult(int code, String[] permissions, int[] grants) {
        super.onRequestPermissionsResult(code, permissions, grants);
        if (grants.length == 0) return;
        for (int grant : grants) {
            if (grant != PackageManager.PERMISSION_GRANTED) {
                if (code == BLUETOOTH_PERMISSION) bleChanged("允许附近设备后才能连接");
                return;
            }
        }
        if (code == BLUETOOTH_PERMISSION) connectOrDisconnect();
        if (code == CAMERA_PERMISSION) requestCamera();
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == ENABLE_BLUETOOTH && result == RESULT_OK) connectOrDisconnect();
    }

    private void bleChanged(String message) {
        if (message != null) bleMessage = message;
        if (camera != null) {
            if (message != null) photoFlash.setText(message);
            refreshShoot();
            return;
        }
        connectionState.setText(bleMessage);
        boolean active = bridge != null && bridge.active();
        connect.setText(active ? (bridge.ready() ? "断开蓝牙" : "取消连接") : "连接蓝牙");
        connect.setEnabled(bridge != null);
        fire.setEnabled(bridge != null && bridge.canFire());
    }

    private void refreshShoot() {
        if (shoot != null) shoot.setEnabled(foreground && cameraReady && bridge.verified() && bridge.canFire());
    }

    @Override protected void onResume() {
        super.onResume();
        foreground = true;
        if (camera != null && viewfinder.isAvailable()) camera.open(viewfinder.getSurfaceTexture(), displayDegrees());
    }

    @Override protected void onPause() {
        foreground = false;
        cameraReady = false;
        captureArmed = false;
        refreshShoot();
        if (camera != null) camera.stop();
        super.onPause();
    }

    @Override public void onBackPressed() {
        if (camera != null) showRemote();
        else super.onBackPressed();
    }

    @Override protected void onDestroy() {
        if (camera != null) {
            camera.release();
            camera = null;
        }
        if (bridge != null) bridge.finish("未连接");
        ui.removeCallbacksAndMessages(null);
        super.onDestroy();
    }

    private int displayDegrees() {
        if (getDisplay() == null) return 0;
        switch (getDisplay().getRotation()) {
            case Surface.ROTATION_90: return 90;
            case Surface.ROTATION_180: return 180;
            case Surface.ROTATION_270: return 270;
            default: return 0;
        }
    }

    private LinearLayout screen() {
        LinearLayout root = column();
        root.setBackgroundColor(BASE);
        root.setOnApplyWindowInsetsListener((v, insets) -> {
            android.graphics.Insets system = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            v.setPadding(system.left, system.top, system.right, system.bottom);
            return WindowInsets.CONSUMED;
        });
        return root;
    }

    private LinearLayout column() {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        return layout;
    }

    private TextView label(String value, int size, int color, boolean bold) {
        TextView label = new TextView(this);
        label.setText(value);
        label.setTextSize(size);
        label.setTextColor(color);
        if (bold) label.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        return label;
    }

    private Button button(String value, boolean primary) {
        Button button = new Button(this);
        button.setText(value);
        button.setTextSize(16);
        button.setAllCaps(false);
        button.setMinimumHeight(dp(54));
        button.setTextColor(new ColorStateList(new int[][]{
            {-android.R.attr.state_enabled}, {}
        }, new int[]{MUTED, primary ? BASE : WHITE}));
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(0x30ffffff),
            surface(primary ? MINT : ACTION, 14), surface(Color.WHITE, 14)));
        button.setBackgroundTintList(null);
        button.setStateListAnimator(null);
        return button;
    }

    private GradientDrawable surface(int color, int radius) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(radius));
        return shape;
    }

    private void add(LinearLayout parent, android.view.View child, int top) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, -2);
        p.topMargin = dp(top);
        parent.addView(child, p);
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
