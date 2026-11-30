package io.github.openorbital;

import android.app.Activity;
import android.content.Context;
import android.content.res.Configuration;
import android.os.PowerManager;
import android.view.WindowManager;

/**
 * Lightweight Android JNI bridge used by PlatformHelper.cpp to keep the CPU/screen
 * alive during long deletion batches and to launch the native WebView login dialog.
 */
public final class PlatformBridge {
    private static PowerManager.WakeLock sWakeLock = null;
    private static WebLoginDialog sLoginDialog = null;

    private PlatformBridge() {}

    private static native void nativeOnWebLoginCookies(String cookieHeader);
    private static native void nativeOnWebLoginCancelled();

    public static boolean isNightMode(final Activity activity) {
        if (activity == null || activity.getResources() == null) {
            return true;
        }
        int uiMode = activity.getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK;
        return uiMode == Configuration.UI_MODE_NIGHT_YES;
    }

    public static void openWebLogin(final Activity activity, final String entryUrl) {
        if (activity == null) {
            nativeOnWebLoginCancelled();
            return;
        }

        activity.runOnUiThread(() -> {
            if (sLoginDialog != null && sLoginDialog.isShowing()) {
                return;
            }
            try {
                sLoginDialog = new WebLoginDialog(activity, entryUrl, new WebLoginDialog.ResultCallback() {
                    @Override
                    public void onCookies(String cookieHeader) {
                        sLoginDialog = null;
                        nativeOnWebLoginCookies(cookieHeader != null ? cookieHeader : "");
                    }

                    @Override
                    public void onCancelled() {
                        sLoginDialog = null;
                        nativeOnWebLoginCancelled();
                    }
                });
                sLoginDialog.show();
            } catch (Throwable t) {
                sLoginDialog = null;
                nativeOnWebLoginCancelled();
            }
        });
    }

    public static synchronized void setKeepAlive(final Activity activity, final boolean active) {
        if (activity == null) {
            return;
        }

        activity.runOnUiThread(() -> {
            if (active) {
                activity.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            } else {
                activity.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            }
        });

        try {
            if (active) {
                if (sWakeLock == null) {
                    PowerManager pm = (PowerManager) activity.getSystemService(Context.POWER_SERVICE);
                    if (pm != null) {
                        sWakeLock = pm.newWakeLock(
                            PowerManager.PARTIAL_WAKE_LOCK,
                            "openORBItal::BatchDeleteWakeLock"
                        );
                        sWakeLock.setReferenceCounted(false);
                    }
                }
                if (sWakeLock != null && !sWakeLock.isHeld()) {
                    // Safety timeout: 30 minutes max so a crash never leaks battery.
                    sWakeLock.acquire(30L * 60L * 1000L);
                }
            } else {
                if (sWakeLock != null && sWakeLock.isHeld()) {
                    sWakeLock.release();
                }
            }
        } catch (SecurityException ignored) {
            // Fall back silently to FLAG_KEEP_SCREEN_ON if WAKE_LOCK is restricted.
        }
    }
}

