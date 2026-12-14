package com.yinshanqi.remote;

import android.annotation.SuppressLint;
import android.content.ContentValues;
import android.content.Context;
import android.graphics.ImageFormat;
import android.graphics.SurfaceTexture;
import android.hardware.camera2.CameraAccessException;
import android.hardware.camera2.CameraCaptureSession;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraDevice;
import android.hardware.camera2.CameraManager;
import android.hardware.camera2.CaptureFailure;
import android.hardware.camera2.CaptureRequest;
import android.hardware.camera2.CaptureResult;
import android.hardware.camera2.TotalCaptureResult;
import android.hardware.camera2.params.StreamConfigurationMap;
import android.media.Image;
import android.media.ImageReader;
import android.net.Uri;
import android.os.Environment;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.SystemClock;
import android.provider.MediaStore;
import android.util.Range;
import android.util.Size;
import android.view.Surface;

import java.io.IOException;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.util.Arrays;
import java.util.Comparator;

final class PhotoCamera {
    interface Listener {
        void previewFormat(Size size, int rotation);
        void state(boolean ready, boolean takingPhoto, String status);
        void exposureStarted(long elapsedRealtimeNanos, boolean fromSensorClock);
    }

    static final long EXPOSURE_NS = 200_000_000L;
    private final Context context;
    private final Listener listener;
    private final HandlerThread thread = new HandlerThread("flash-camera");
    private final Handler worker;
    private int generation;
    private boolean busy;
    private boolean realtimeClock;
    private int jpegOrientation;
    private int sensitivity;
    private Range<Integer> isoRange;
    private CameraDevice device;
    private CameraCaptureSession session;
    private Surface preview;
    private ImageReader reader;
    private Runnable captureTimeout;

    PhotoCamera(Context context, Listener listener) {
        this.context = context;
        this.listener = listener;
        thread.start();
        worker = new Handler(thread.getLooper());
    }

    void open(SurfaceTexture texture, int displayDegrees) {
        worker.post(() -> openCamera(texture, displayDegrees));
    }

    void stop() { worker.post(this::closeCamera); }

    void release() {
        worker.post(() -> {
            closeCamera();
            thread.quitSafely();
        });
    }

    @SuppressLint("MissingPermission") // The Activity has acquired CAMERA before creating this session.
    private void openCamera(SurfaceTexture texture, int displayDegrees) {
        closeCamera();
        int token = generation;
        listener.state(false, false, "正在打开后置相机");
        CameraManager manager = context.getSystemService(CameraManager.class);
        try {
            for (String id : manager.getCameraIdList()) {
                CameraCharacteristics info = manager.getCameraCharacteristics(id);
                Integer facing = info.get(CameraCharacteristics.LENS_FACING);
                Range<Long> exposure = info.get(CameraCharacteristics.SENSOR_INFO_EXPOSURE_TIME_RANGE);
                int[] capabilities = info.get(CameraCharacteristics.REQUEST_AVAILABLE_CAPABILITIES);
                if (facing == null || facing != CameraCharacteristics.LENS_FACING_BACK ||
                    capabilities == null || !Arrays.stream(capabilities).anyMatch(
                        value -> value == CameraCharacteristics.REQUEST_AVAILABLE_CAPABILITIES_MANUAL_SENSOR) ||
                    exposure == null || !exposure.contains(EXPOSURE_NS)) continue;
                StreamConfigurationMap streams = info.get(CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP);
                isoRange = info.get(CameraCharacteristics.SENSOR_INFO_SENSITIVITY_RANGE);
                if (streams == null || isoRange == null) continue;
                Size previewSize = chooseSize(streams.getOutputSizes(SurfaceTexture.class), 1_300_000);
                Size photoSize = chooseSize(streams.getOutputSizes(ImageFormat.JPEG), 6_100_000);
                if (previewSize == null || photoSize == null) continue;

                Integer source = info.get(CameraCharacteristics.SENSOR_INFO_TIMESTAMP_SOURCE);
                realtimeClock = source != null && source == CameraCharacteristics.SENSOR_INFO_TIMESTAMP_SOURCE_REALTIME;
                Integer orientation = info.get(CameraCharacteristics.SENSOR_ORIENTATION);
                jpegOrientation = ((orientation == null ? 0 : orientation) - displayDegrees + 360) % 360;
                sensitivity = isoRange.clamp(200);
                texture.setDefaultBufferSize(previewSize.getWidth(), previewSize.getHeight());
                listener.previewFormat(previewSize, jpegOrientation);
                preview = new Surface(texture);
                reader = ImageReader.newInstance(photoSize.getWidth(), photoSize.getHeight(), ImageFormat.JPEG, 2);
                reader.setOnImageAvailableListener(this::saveImage, worker);
                manager.openCamera(id, new CameraDevice.StateCallback() {
                    @Override public void onOpened(CameraDevice camera) {
                        if (token != generation) { camera.close(); return; }
                        device = camera;
                        createSession(token);
                    }

                    @Override public void onDisconnected(CameraDevice camera) {
                        camera.close();
                        if (token == generation) fail("相机已断开");
                    }

                    @Override public void onError(CameraDevice camera, int error) {
                        camera.close();
                        if (token == generation) fail("相机打开失败（" + error + "）");
                    }
                }, worker);
                return;
            }
            fail("后置相机需支持 1/5 秒手动曝光");
        } catch (CameraAccessException | IllegalStateException | IllegalArgumentException | SecurityException e) {
            fail("相机暂不可用");
        }
    }

    private static Size chooseSize(Size[] sizes, int maxPixels) {
        if (sizes == null || sizes.length == 0) return null;
        Comparator<Size> area = Comparator.comparingInt(s -> s.getWidth() * s.getHeight());
        return Arrays.stream(sizes).filter(s -> s.getWidth() * s.getHeight() <= maxPixels &&
                Math.abs(3 * s.getWidth() - 4 * s.getHeight()) <= 4).max(area)
                .orElseGet(() -> Arrays.stream(sizes).filter(s -> s.getWidth() * s.getHeight() <= maxPixels)
                    .max(area).orElseGet(() -> Arrays.stream(sizes).min(area).get()));
    }

    @SuppressWarnings("deprecation")
    private void createSession(int token) {
        try {
            device.createCaptureSession(Arrays.asList(preview, reader.getSurface()),
                new CameraCaptureSession.StateCallback() {
                    @Override public void onConfigured(CameraCaptureSession configured) {
                        if (token != generation) { configured.close(); return; }
                        session = configured;
                        startPreview();
                    }

                    @Override public void onConfigureFailed(CameraCaptureSession failed) {
                        failed.close();
                        if (token == generation) fail("无法建立相机预览");
                    }
                }, worker);
        } catch (CameraAccessException | IllegalStateException | IllegalArgumentException e) {
            fail("无法建立相机预览");
        }
    }

    private void startPreview() {
        try {
            CaptureRequest.Builder request = device.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW);
            request.addTarget(preview);
            request.set(CaptureRequest.CONTROL_AE_MODE, CaptureRequest.CONTROL_AE_MODE_ON);
            request.set(CaptureRequest.FLASH_MODE, CaptureRequest.FLASH_MODE_OFF);
            request.set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_PICTURE);
            session.setRepeatingRequest(request.build(), new CameraCaptureSession.CaptureCallback() {
                @Override public void onCaptureCompleted(CameraCaptureSession from, CaptureRequest ignored, TotalCaptureResult result) {
                    if (from != session) return;
                    Integer iso = result.get(CaptureResult.SENSOR_SENSITIVITY);
                    if (iso != null) sensitivity = isoRange.clamp(Math.min(iso, 400));
                }
            }, worker);
            listener.state(true, false, "1/5 秒 · 实验性闪光同步");
        } catch (CameraAccessException | IllegalStateException | IllegalArgumentException e) {
            fail("相机预览启动失败");
        }
    }

    void capture() { worker.post(this::requestPhoto); }

    private void requestPhoto() {
        if (session == null || busy) return;
        busy = true;
        listener.state(false, true, "正在拍摄");
        try {
            CaptureRequest.Builder request = device.createCaptureRequest(CameraDevice.TEMPLATE_STILL_CAPTURE);
            request.addTarget(reader.getSurface());
            request.set(CaptureRequest.CONTROL_AE_MODE, CaptureRequest.CONTROL_AE_MODE_OFF);
            request.set(CaptureRequest.FLASH_MODE, CaptureRequest.FLASH_MODE_OFF);
            request.set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_PICTURE);
            request.set(CaptureRequest.SENSOR_EXPOSURE_TIME, EXPOSURE_NS);
            request.set(CaptureRequest.SENSOR_FRAME_DURATION, EXPOSURE_NS);
            request.set(CaptureRequest.SENSOR_SENSITIVITY, sensitivity);
            request.set(CaptureRequest.JPEG_ORIENTATION, jpegOrientation);
            session.capture(request.build(), new CameraCaptureSession.CaptureCallback() {
                @Override public void onCaptureStarted(CameraCaptureSession from, CaptureRequest ignored,
                                                       long timestamp, long frame) {
                    if (from != session || !busy) return;
                    listener.exposureStarted(realtimeClock ? timestamp : SystemClock.elapsedRealtimeNanos(), realtimeClock);
                }

                @Override public void onCaptureFailed(CameraCaptureSession from, CaptureRequest ignored, CaptureFailure failure) {
                    if (from == session && busy) finishPhoto("拍摄失败");
                }
            }, worker);
            captureTimeout = () -> fail("拍摄超时，请重新进入联动相机");
            worker.postDelayed(captureTimeout, 6000);
        } catch (CameraAccessException | IllegalStateException | IllegalArgumentException e) {
            finishPhoto("拍摄失败");
        }
    }

    private void saveImage(ImageReader source) {
        if (source != reader) return;
        try (Image image = source.acquireNextImage()) {
            if (image == null || !busy) return;
            ByteBuffer buffer = image.getPlanes()[0].getBuffer();
            byte[] jpeg = new byte[buffer.remaining()];
            buffer.get(jpeg);
            writePhoto(jpeg);
            finishPhoto("照片已存入相册");
        } catch (IOException | IllegalStateException | SecurityException e) {
            finishPhoto("照片保存失败");
        }
    }

    private void writePhoto(byte[] jpeg) throws IOException {
        ContentValues values = new ContentValues();
        values.put(MediaStore.Images.Media.DISPLAY_NAME, "Yinshanqi_" + System.currentTimeMillis() + ".jpg");
        values.put(MediaStore.Images.Media.MIME_TYPE, "image/jpeg");
        values.put(MediaStore.Images.Media.RELATIVE_PATH, Environment.DIRECTORY_PICTURES + "/Yinshanqi");
        values.put(MediaStore.Images.Media.IS_PENDING, 1);
        Uri uri = context.getContentResolver().insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values);
        if (uri == null) throw new IOException("MediaStore insert failed");
        boolean committed = false;
        try {
            try (OutputStream stream = context.getContentResolver().openOutputStream(uri)) {
                if (stream == null) throw new IOException("No output stream");
                stream.write(jpeg);
            }
            values.clear();
            values.put(MediaStore.Images.Media.IS_PENDING, 0);
            committed = context.getContentResolver().update(uri, values, null, null) == 1;
            if (!committed) throw new IOException("MediaStore update failed");
        } finally {
            if (!committed) context.getContentResolver().delete(uri, null, null);
        }
    }

    private void finishPhoto(String message) {
        if (captureTimeout != null) worker.removeCallbacks(captureTimeout);
        captureTimeout = null;
        busy = false;
        listener.state(session != null, false, message);
    }

    private void fail(String message) {
        closeCamera();
        listener.state(false, false, message);
    }

    private void closeCamera() {
        ++generation;
        if (captureTimeout != null) worker.removeCallbacks(captureTimeout);
        captureTimeout = null;
        busy = false;
        if (session != null) { session.close(); session = null; }
        if (device != null) { device.close(); device = null; }
        if (reader != null) { reader.close(); reader = null; }
        if (preview != null) { preview.release(); preview = null; }
    }
}
