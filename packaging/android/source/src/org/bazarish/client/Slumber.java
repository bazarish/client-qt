// Bazarish project (c) 2026
package org.bazarish.client;

import android.app.AlarmManager;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;

public final class Slumber {
    private static final long STIR_MILLIS = 5000;
    private static final String ALARM_TAG = "bazarish:link";
    private static final AlarmManager.OnAlarmListener ALARM = Slumber::alarmed;

    private static PowerManager.WakeLock working = null;
    private static PowerManager.WakeLock stirring = null;

    static native void woke();

    private Slumber() {}

    static synchronized void prepare(Context context) {
        PowerManager power = context.getSystemService(PowerManager.class);
        working = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "bazarish:running");
        working.setReferenceCounted(false);
        stirring = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "bazarish:stirring");
        stirring.setReferenceCounted(false);
    }

    public static synchronized void stayAwake(boolean on) {
        if (on) {
            working.acquire();
        } else {
            working.release();
        }
    }

    public static synchronized void stir() {
        stirring.acquire(STIR_MILLIS);
    }

    public static void wakeAt(long elapsedMillis) {
        Shade.app.getSystemService(AlarmManager.class).setExact(
            AlarmManager.ELAPSED_REALTIME_WAKEUP, elapsedMillis, ALARM_TAG, ALARM,
            new Handler(Looper.getMainLooper()));
    }

    private static void alarmed() {
        stir();
        woke();
    }
}
