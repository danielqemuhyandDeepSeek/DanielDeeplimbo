package org.libsdl.app;

import android.media.*;
import android.util.Log;

public class SDLAudioManager
{
    protected static final String TAG = "SDLAudio";

    //LIMBO:
    public static AudioTrack mAudioTrack;
    public static AudioRecord mAudioRecord;
    //LIMBO

    // LIMBO: 缓存上次打开参数，用于蓝牙耳机断开/锁屏后 AudioTrack 失效时自动重建
    private static int mLastSampleRate;
    private static boolean mLastIs16Bit;
    private static boolean mLastIsStereo;
    private static int mLastDesiredFrames;

    public static void initialize() {
        mAudioTrack = null;
        mAudioRecord = null;
        mLastSampleRate = 0;
        mLastIs16Bit = false;
        mLastIsStereo = false;
        mLastDesiredFrames = 0;
    }

    // LIMBO: 释放当前失效的 AudioTrack
    private static synchronized void releaseAudioTrack() {
        if (mAudioTrack != null) {
            try { mAudioTrack.stop(); } catch (Exception e) { }
            try { mAudioTrack.release(); } catch (Exception e) { }
            mAudioTrack = null;
        }
    }

    // LIMBO: 在子线程重建 AudioTrack（audioOpen 内部有 1s 延时，不能阻塞音频线程）
    private static synchronized void rebuildAudioTrack() {
        if (mAudioTrack != null || mLastSampleRate <= 0) {
            return;
        }
        new Thread(new Runnable() {
            @Override
            public void run() {
                audioOpen(mLastSampleRate, mLastIs16Bit, mLastIsStereo, mLastDesiredFrames);
            }
        }, "DDK-AudioRebuild").start();
    }

    // Audio

    /**
     * This method is called by SDL using JNI.
     */
    public static int audioOpen(int sampleRate, boolean is16Bit, boolean isStereo, int desiredFrames) {
        // LIMBO: a small delay seems to fix a weird issue with StackOverflowError
        try {
            Thread.sleep(1000);
        } catch (InterruptedException e) {
            e.printStackTrace();
        }
        // LIMBO
        int channelConfig = isStereo ? AudioFormat.CHANNEL_CONFIGURATION_STEREO : AudioFormat.CHANNEL_CONFIGURATION_MONO;
        int audioFormat = is16Bit ? AudioFormat.ENCODING_PCM_16BIT : AudioFormat.ENCODING_PCM_8BIT;
        int frameSize = (isStereo ? 2 : 1) * (is16Bit ? 2 : 1);

        // LIMBO: 缓存参数，供 AudioTrack 失效后自动重建使用
        mLastSampleRate = sampleRate;
        mLastIs16Bit = is16Bit;
        mLastIsStereo = isStereo;
        mLastDesiredFrames = desiredFrames;

        Log.v(TAG, "SDL audio: wanted " + (isStereo ? "stereo" : "mono") + " " + (is16Bit ? "16-bit" : "8-bit") + " " + (sampleRate / 1000f) + "kHz, " + desiredFrames + " frames buffer");

        // Let the user pick a larger buffer if they really want -- but ye
        // gods they probably shouldn't, the minimums are horrifyingly high
        // latency already
        desiredFrames = Math.max(desiredFrames, (AudioTrack.getMinBufferSize(sampleRate, channelConfig, audioFormat) + frameSize - 1) / frameSize);

        if (mAudioTrack == null) {
            mAudioTrack = new AudioTrack(AudioManager.STREAM_MUSIC, sampleRate,
                    channelConfig, audioFormat, desiredFrames * frameSize, AudioTrack.MODE_STREAM);

            // Instantiating AudioTrack can "succeed" without an exception and the track may still be invalid
            // Ref: https://android.googlesource.com/platform/frameworks/base/+/refs/heads/master/media/java/android/media/AudioTrack.java
            // Ref: http://developer.android.com/reference/android/media/AudioTrack.html#getState()

            if (mAudioTrack.getState() != AudioTrack.STATE_INITIALIZED) {
                Log.e(TAG, "Failed during initialization of Audio Track");
                mAudioTrack = null;
                return -1;
            }

            mAudioTrack.play();
        }

        Log.v(TAG, "SDL audio: got " + ((mAudioTrack.getChannelCount() >= 2) ? "stereo" : "mono") + " " + ((mAudioTrack.getAudioFormat() == AudioFormat.ENCODING_PCM_16BIT) ? "16-bit" : "8-bit") + " " + (mAudioTrack.getSampleRate() / 1000f) + "kHz, " + desiredFrames + " frames buffer");

        return 0;
    }

    /**
     * This method is called by SDL using JNI.
     */
    public static void audioWriteShortBuffer(short[] buffer) {
        final AudioTrack track = mAudioTrack;
        if (track == null) {
            Log.e(TAG, "Attempted to make audio call with uninitialized audio!");
            return;
        }

        try {
            for (int i = 0; i < buffer.length; ) {
                int result = track.write(buffer, i, buffer.length - i);
                if (result > 0) {
                    i += result;
                } else if (result == 0) {
                    try {
                        Thread.sleep(1);
                    } catch(InterruptedException e) {
                        // Nom nom
                    }
                } else {
                    Log.w(TAG, "SDL audio: error return from write(short)");
                    return;
                }
            }
        } catch (IllegalStateException e) {
            // LIMBO: AudioTrack 底层失效（蓝牙耳机断开等），释放并自动重建，避免 native 崩溃
            Log.w(TAG, "SDL audio: AudioTrack invalidated, releasing and rebuilding");
            releaseAudioTrack();
            rebuildAudioTrack();
        }
    }

    /**
     * This method is called by SDL using JNI.
     */
    public static void audioWriteByteBuffer(byte[] buffer) {
        final AudioTrack track = mAudioTrack;
        if (track == null) {
            Log.e(TAG, "Attempted to make audio call with uninitialized audio!");
            return;
        }

        try {
            for (int i = 0; i < buffer.length; ) {
                int result = track.write(buffer, i, buffer.length - i);
                if (result > 0) {
                    i += result;
                } else if (result == 0) {
                    try {
                        Thread.sleep(1);
                    } catch(InterruptedException e) {
                        // Nom nom
                    }
                } else {
                    Log.w(TAG, "SDL audio: error return from write(byte)");
                    return;
                }
            }
        } catch (IllegalStateException e) {
            // LIMBO: AudioTrack 底层失效（蓝牙耳机断开等），释放并自动重建，避免 native 崩溃
            Log.w(TAG, "SDL audio: AudioTrack invalidated, releasing and rebuilding");
            releaseAudioTrack();
            rebuildAudioTrack();
        }
    }

    /**
     * This method is called by SDL using JNI.
     */
    public static int captureOpen(int sampleRate, boolean is16Bit, boolean isStereo, int desiredFrames) {
        int channelConfig = isStereo ? AudioFormat.CHANNEL_CONFIGURATION_STEREO : AudioFormat.CHANNEL_CONFIGURATION_MONO;
        int audioFormat = is16Bit ? AudioFormat.ENCODING_PCM_16BIT : AudioFormat.ENCODING_PCM_8BIT;
        int frameSize = (isStereo ? 2 : 1) * (is16Bit ? 2 : 1);

        Log.v(TAG, "SDL capture: wanted " + (isStereo ? "stereo" : "mono") + " " + (is16Bit ? "16-bit" : "8-bit") + " " + (sampleRate / 1000f) + "kHz, " + desiredFrames + " frames buffer");

        // Let the user pick a larger buffer if they really want -- but ye
        // gods they probably shouldn't, the minimums are horrifyingly high
        // latency already
        desiredFrames = Math.max(desiredFrames, (AudioRecord.getMinBufferSize(sampleRate, channelConfig, audioFormat) + frameSize - 1) / frameSize);

        if (mAudioRecord == null) {
            mAudioRecord = new AudioRecord(MediaRecorder.AudioSource.DEFAULT, sampleRate,
                    channelConfig, audioFormat, desiredFrames * frameSize);

            // see notes about AudioTrack state in audioOpen(), above. Probably also applies here.
            if (mAudioRecord.getState() != AudioRecord.STATE_INITIALIZED) {
                Log.e(TAG, "Failed during initialization of AudioRecord");
                mAudioRecord.release();
                mAudioRecord = null;
                return -1;
            }

            mAudioRecord.startRecording();
        }

        Log.v(TAG, "SDL capture: got " + ((mAudioRecord.getChannelCount() >= 2) ? "stereo" : "mono") + " " + ((mAudioRecord.getAudioFormat() == AudioFormat.ENCODING_PCM_16BIT) ? "16-bit" : "8-bit") + " " + (mAudioRecord.getSampleRate() / 1000f) + "kHz, " + desiredFrames + " frames buffer");

        return 0;
    }

    /** This method is called by SDL using JNI. */
    public static int captureReadShortBuffer(short[] buffer, boolean blocking) {
        // !!! FIXME: this is available in API Level 23. Until then, we always block.  :(
        //return mAudioRecord.read(buffer, 0, buffer.length, blocking ? AudioRecord.READ_BLOCKING : AudioRecord.READ_NON_BLOCKING);
        return mAudioRecord.read(buffer, 0, buffer.length);
    }

    /** This method is called by SDL using JNI. */
    public static int captureReadByteBuffer(byte[] buffer, boolean blocking) {
        // !!! FIXME: this is available in API Level 23. Until then, we always block.  :(
        //return mAudioRecord.read(buffer, 0, buffer.length, blocking ? AudioRecord.READ_BLOCKING : AudioRecord.READ_NON_BLOCKING);
        return mAudioRecord.read(buffer, 0, buffer.length);
    }


    /** This method is called by SDL using JNI. */
    public static void audioClose() {
        releaseAudioTrack();
    }

    /** This method is called by SDL using JNI. */
    public static void captureClose() {
        if (mAudioRecord != null) {
            mAudioRecord.stop();
            mAudioRecord.release();
            mAudioRecord = null;
        }
    }

    public static native int nativeSetupJNI();
}
