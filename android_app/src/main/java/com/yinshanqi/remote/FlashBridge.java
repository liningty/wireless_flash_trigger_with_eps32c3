package com.yinshanqi.remote;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothStatusCodes;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.Context;
import android.os.Build;
import android.os.Handler;
import android.os.ParcelUuid;
import android.os.SystemClock;

import java.nio.charset.StandardCharsets;
import java.util.Collections;
import java.util.UUID;

/** Serializes Android's GATT operations on the UI handler. */
@SuppressLint("MissingPermission") // The Activity requests Nearby Devices before connecting.
final class FlashBridge {
    interface Listener {
        void update(String status);
    }

    private static final UUID SERVICE = UUID.fromString("0f0839b4-6c9a-41c8-a880-5999f22c71d0");
    private static final UUID TRIGGER = UUID.fromString("0f0839b4-6c9a-41c8-a880-5999f22c71d1");
    private static final byte[] FIRE = {'F', 'I', 'R', 'E'};
    private static final long COOLDOWN_MS = 350;
    private final Context context;
    private final BluetoothAdapter adapter;
    private final Handler ui;
    private final Listener listener;
    private BluetoothLeScanner scanner;
    private ScanCallback scannerCallback;
    private BluetoothGatt connection;
    private BluetoothGattCharacteristic trigger;
    private Runnable timeout;
    private boolean writing;
    private boolean verified;
    private boolean pairing;
    private boolean retryAfterBond;
    private int bondAttempts;
    private Runnable bondPoll;
    private long lastWrite;

    FlashBridge(Context context, BluetoothAdapter adapter, Handler ui, Listener listener) {
        this.context = context;
        this.adapter = adapter;
        this.ui = ui;
        this.listener = listener;
    }

    boolean active() { return scanner != null || connection != null; }
    boolean ready() { return trigger != null; }
    boolean verified() { return verified; }
    boolean canFire() {
        return ready() && !writing && !pairing &&
            SystemClock.elapsedRealtime() - lastWrite >= COOLDOWN_MS;
    }

    void scan() {
        if (active()) return;
        scanner = adapter.getBluetoothLeScanner();
        if (scanner == null) {
            listener.update("请开启手机蓝牙");
            return;
        }
        scannerCallback = new ScanCallback() {
            @Override public void onScanResult(int type, ScanResult result) {
                ui.post(() -> {
                    if (scannerCallback != this) return;
                    stopScan();
                    armTimeout(16000, "连接超时，请确认网页已断开");
                    listener.update("正在连接 Yinshanqi BLE");
                    try {
                        connection = result.getDevice().connectGatt(context, false, gattCallback,
                            BluetoothDevice.TRANSPORT_LE);
                        if (connection == null) finish("无法打开蓝牙连接");
                    } catch (SecurityException e) {
                        finish("请允许附近设备权限");
                    }
                });
            }

            @Override public void onScanFailed(int error) {
                ui.post(() -> {
                    if (scannerCallback == this) finish("蓝牙扫描失败（" + error + "）");
                });
            }
        };
        ScanFilter filter = new ScanFilter.Builder().setServiceUuid(new ParcelUuid(SERVICE)).build();
        ScanSettings settings = new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build();
        try {
            scanner.startScan(Collections.singletonList(filter), settings, scannerCallback);
            armTimeout(9000, "未找到设备，请确认 S3 已启动并断开其他客户端");
            listener.update("正在搜索引闪器");
        } catch (SecurityException e) {
            finish("请允许附近设备权限");
        }
    }

    private final BluetoothGattCallback gattCallback = new BluetoothGattCallback() {
        @Override public void onConnectionStateChange(BluetoothGatt gatt, int status, int state) {
            ui.post(() -> {
                if (connection != gatt) return;
                if (status != BluetoothGatt.GATT_SUCCESS || state == BluetoothProfile.STATE_DISCONNECTED) {
                    finish("连接已断开");
                } else if (state == BluetoothProfile.STATE_CONNECTED) {
                    if (!gatt.discoverServices()) finish("无法读取引闪服务");
                }
            });
        }

        @Override public void onServicesDiscovered(BluetoothGatt gatt, int status) {
            ui.post(() -> {
                if (connection != gatt) return;
                BluetoothGattService service = gatt.getService(SERVICE);
                BluetoothGattCharacteristic characteristic = service == null ? null : service.getCharacteristic(TRIGGER);
                if (status != BluetoothGatt.GATT_SUCCESS || characteristic == null ||
                        (characteristic.getProperties() & BluetoothGattCharacteristic.PROPERTY_WRITE) == 0 ||
                        !gatt.readCharacteristic(characteristic)) {
                    finish("引闪服务不可用");
                }
            });
        }

        @Override public void onCharacteristicRead(BluetoothGatt gatt, BluetoothGattCharacteristic c,
                                                    byte[] value, int status) {
            receive(gatt, c, value, status);
        }

        @SuppressWarnings("deprecation")
        @Override public void onCharacteristicRead(BluetoothGatt gatt, BluetoothGattCharacteristic c, int status) {
            receive(gatt, c, c.getValue(), status);
        }

        @Override public void onCharacteristicWrite(BluetoothGatt gatt, BluetoothGattCharacteristic c, int status) {
            ui.post(() -> {
                if (connection != gatt || !writing || !TRIGGER.equals(c.getUuid())) return;
                cancelTimeout();
                writing = false;
                if (status == BluetoothGatt.GATT_SUCCESS) {
                    pairing = false;
                    retryAfterBond = false;
                    cancelBondPoll();
                    verified = true;
                    listener.update("同步脉冲已发送");
                } else if (status == BluetoothGatt.GATT_INSUFFICIENT_AUTHENTICATION ||
                           status == BluetoothGatt.GATT_INSUFFICIENT_ENCRYPTION) {
                    verified = false;
                    pairing = true;
                    retryAfterBond = true;
                    listener.update("需要蓝牙配对，请在系统弹窗中完成配对");
                    startBondPoll(gatt);
                } else {
                    listener.update("试闪失败（" + status + "），检查配对和同步线");
                }
                ui.postDelayed(() -> {
                    if (connection == gatt && !writing) listener.update(null);
                }, COOLDOWN_MS);
            });
        }
    };

    private void receive(BluetoothGatt gatt, BluetoothGattCharacteristic c, byte[] bytes, int status) {
        String line = bytes == null ? "" : new String(bytes, StandardCharsets.US_ASCII);
        ui.post(() -> {
            if (connection != gatt || !TRIGGER.equals(c.getUuid())) return;
            if (status != BluetoothGatt.GATT_SUCCESS || !("READY".equals(line) || "LINE_LOW".equals(line))) {
                finish("引闪器状态读取失败");
                return;
            }
            cancelTimeout();
            trigger = c;
            listener.update("READY".equals(line) ? "已连接 · 同步线就绪" : "已连接 · 同步线处于低电平");
        });
    }

    @SuppressWarnings("deprecation")
    boolean fire() {
        if (!canFire()) return false;
        writing = true;
        boolean queued;
        try {
            if (Build.VERSION.SDK_INT >= 33) {
                queued = connection.writeCharacteristic(trigger, FIRE, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT)
                    == BluetoothStatusCodes.SUCCESS;
            } else {
                trigger.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);
                queued = trigger.setValue(FIRE) && connection.writeCharacteristic(trigger);
            }
        } catch (SecurityException e) {
            finish("请允许附近设备权限");
            return false;
        }
        if (!queued) {
            writing = false;
            listener.update("蓝牙写入未排队");
            return false;
        }
        lastWrite = SystemClock.elapsedRealtime();
        armTimeout(verified ? 5000 : 30000, "试闪等待超时，请重新连接");
        listener.update(verified ? "正在发送试闪" : "正在发送 · 系统询问时请完成配对");
        return true;
    }

    void finish(String message) {
        cancelTimeout();
        cancelBondPoll();
        pairing = false;
        retryAfterBond = false;
        stopScan();
        BluetoothGatt old = connection;
        connection = null;
        trigger = null;
        writing = false;
        verified = false;
        lastWrite = 0;
        if (old != null) {
            try { old.disconnect(); } catch (SecurityException ignored) { }
            try { old.close(); } catch (SecurityException ignored) { }
        }
        listener.update(message);
    }

    private void startBondPoll(BluetoothGatt gatt) {
        cancelBondPoll();
        retryAfterBond = true;
        bondAttempts = 0;
        BluetoothDevice device = gatt.getDevice();
        try {
            if (device.getBondState() == BluetoothDevice.BOND_NONE) {
                device.createBond();
            }
        } catch (SecurityException e) {
            finish("请允许附近设备权限");
            return;
        }
        bondPoll = new Runnable() {
            @Override public void run() {
                if (connection != gatt || !retryAfterBond) return;
                int state;
                try {
                    state = device.getBondState();
                } catch (SecurityException e) {
                    finish("请允许附近设备权限");
                    return;
                }
                if (state == BluetoothDevice.BOND_BONDED) {
                    retryAfterBond = false;
                    pairing = false;
                    listener.update("配对完成，正在重试试闪");
                    final Runnable retry = new Runnable() {
                        @Override public void run() {
                            if (connection != gatt) return;
                            if (canFire()) {
                                fire();
                            } else if (!writing) {
                                ui.postDelayed(this, 400);
                            }
                        }
                    };
                    ui.postDelayed(retry, 400);
                    return;
                }
                if (++bondAttempts < 75) {
                    ui.postDelayed(this, 400);
                } else {
                    pairing = false;
                    retryAfterBond = false;
                    listener.update("配对超时，请在系统蓝牙设置配对后重试");
                }
            }
        };
        ui.postDelayed(bondPoll, 400);
    }

    private void cancelBondPoll() {
        if (bondPoll != null) {
            ui.removeCallbacks(bondPoll);
            bondPoll = null;
        }
    }

    private void stopScan() {
        if (scanner != null) {
            try { scanner.stopScan(scannerCallback); } catch (SecurityException ignored) { }
        }
        scanner = null;
        scannerCallback = null;
    }

    private void armTimeout(long delay, String message) {
        cancelTimeout();
        timeout = () -> finish(message);
        ui.postDelayed(timeout, delay);
    }

    private void cancelTimeout() {
        if (timeout != null) ui.removeCallbacks(timeout);
        timeout = null;
    }
}
