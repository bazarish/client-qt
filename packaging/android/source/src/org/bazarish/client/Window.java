// Bazarish project (c) 2026
package org.bazarish.client;

import android.Manifest;
import android.app.Activity;
import android.app.KeyguardManager;
import android.app.NotificationManager;
import android.app.UiModeManager;
import android.content.ClipData;
import android.content.ClipDescription;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.content.pm.verify.domain.DomainVerificationManager;
import android.content.pm.verify.domain.DomainVerificationUserState;
import android.hardware.biometrics.BiometricManager;
import android.hardware.biometrics.BiometricPrompt;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.os.ResultReceiver;
import android.os.ext.SdkExtensions;
import android.provider.MediaStore;
import android.provider.Settings;
import android.view.HapticFeedbackConstants;
import android.view.OrientationEventListener;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import androidx.core.content.FileProvider;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.Consumer;

public final class Window {
    private static final int ASK_NOTIFICATIONS = 1;
    static final int PICK_PICTURES = 2;
    static final int PICK_AVATAR = 3;
    // The R SDK extension that brought the system photo picker to Android 11 and 12.
    private static final int PICKER_EXTENSION = 2;
    private static final String HELD = "held";
    private static final String HELD_ANSWER = "answer";
    private static final String HELD_LINK = "link";
    private static final String LINK_HOST = "bazari.sh";
    private static final String PICTURE_MIME = "image/*";
    private static final String CLIPBOARD_DIR = "clipboard";
    private static final String CLIPBOARD_PICTURE = "picture";
    private static final String FILE_PROVIDER = ".qtprovider";

    private static volatile int gestureLeft = 0;
    private static volatile int gestureRight = 0;
    private static final int FINGERPRINT = BiometricManager.Authenticators.BIOMETRIC_STRONG;
    private static final int OWNER = BiometricManager.Authenticators.BIOMETRIC_STRONG
        | BiometricManager.Authenticators.DEVICE_CREDENTIAL;
    private static final int LIGHT_BARS = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
        | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;

    static Context app;
    static WeakReference<Activity> window = new WeakReference<>(null);
    private static boolean captureAllowed = false;
    private static boolean recentsHidden = false;
    private static volatile boolean resumed = false;
    private static volatile boolean focused = false;
    private static volatile boolean nativesReady = false;
    private static volatile String[] shown = new String[0];
    private static final int QUARTER_TURN = 90;
    private static final int FULL_TURN = 360;
    private static OrientationEventListener tiltWatch;
    private static volatile int tilt = 0;

    static native void conversationOpened(String account, String peer);
    static native void callAnswered();
    static native void linkOpened(String link);
    static native void unlocked();
    static native void coreListening();
    static native void coreRefused(String why);
    static native void keyboardCovers(int pixels);
    static native void picturesPicked(String[] uris);
    static native void avatarPicked(String uri);
    static native void fingerprintAnswered(boolean ok);
    static native void ownerConfirmed(boolean ok);
    static native void resumedChanged(boolean on);
    static native void focusChanged(boolean on);
    static native void hardwareKeyboardChanged(boolean on);

    private Window() {}

    // How far the phone is turned from upright, in quarter turns clockwise, while a camera is open.
    public static void followTilt(boolean on) {
        new Handler(Looper.getMainLooper()).post(() -> {
            if (!on) {
                if (tiltWatch != null) {
                    tiltWatch.disable();
                }
                return;
            }
            if (tiltWatch == null) {
                tiltWatch = new OrientationEventListener(app) {
                    @Override
                    public void onOrientationChanged(int degrees) {
                        if (degrees != ORIENTATION_UNKNOWN) {
                            tilt = (degrees + QUARTER_TURN / 2) / QUARTER_TURN * QUARTER_TURN % FULL_TURN;
                        }
                    }
                };
            }
            if (tiltWatch.canDetectOrientation()) {
                tiltWatch.enable();
            }
        });
    }

    public static int tilt() {
        return tilt;
    }

    // The core may be up already or not at all: either way it answers once it listens.
    public static void startCore() {
        ResultReceiver listener = new ResultReceiver(new Handler(Looper.getMainLooper())) {
            @Override
            protected void onReceiveResult(int resultCode, Bundle resultData) {
                if (resultCode == Shade.CORE_REFUSED) {
                    coreRefused(resultData.getString(Shade.EXTRA_REFUSAL));
                } else {
                    coreListening();
                }
            }
        };
        // The window is in sight, so a plain start is allowed; the core comes forward once, as it is made.
        app.startService(new Intent(app, BazarishService.class)
            .putExtra(Shade.EXTRA_LISTENER, listener));
    }

    public static boolean canPickPictures() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
            || SdkExtensions.getExtensionVersion(Build.VERSION_CODES.R) >= PICKER_EXTENSION;
    }

    public static void pickPictures(boolean several) {
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        // Without a type the photo picker lists videos beside the photos.
        Intent pick = new Intent(MediaStore.ACTION_PICK_IMAGES);
        if (several) {
            pick.putExtra(MediaStore.EXTRA_PICK_IMAGES_MAX, MediaStore.getPickImagesMaxLimit());
        }
        shown.runOnUiThread(() -> shown.startActivityForResult(pick, PICK_PICTURES));
    }

    public static void pickAvatar() {
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        Intent pick = new Intent(MediaStore.ACTION_PICK_IMAGES).setType("image/*");
        shown.runOnUiThread(() -> shown.startActivityForResult(pick, PICK_AVATAR));
    }

    // Backing out of the picker comes as an empty address.
    static void avatarChosen(int resultCode, Intent result) {
        boolean chosen = resultCode == Activity.RESULT_OK && result != null && result.getData() != null;
        avatarPicked(chosen ? result.getData().toString() : "");
    }

    // Several pictures come as clip data, a single one as the data itself.
    static void picked(int resultCode, Intent result) {
        if (resultCode != Activity.RESULT_OK || result == null) {
            return;
        }
        ClipData clip = result.getClipData();
        if (clip == null) {
            Uri single = result.getData();
            if (single != null) {
                picturesPicked(new String[] {single.toString()});
            }
            return;
        }
        ArrayList<String> uris = new ArrayList<>();
        for (int i = 0; i < clip.getItemCount(); ++i) {
            Uri uri = clip.getItemAt(i).getUri();
            if (uri != null) {
                uris.add(uri.toString());
            }
        }
        if (!uris.isEmpty()) {
            picturesPicked(uris.toArray(new String[0]));
        }
    }

    // Until the user allows it, screenshots, recordings and the recent-apps preview show nothing.
    static void guardCapture(Activity shown) {
        if (captureAllowed) {
            shown.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_SECURE);
        } else {
            shown.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        }
    }

    static void guardRecents(Activity shown) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            shown.setRecentsScreenshotEnabled(!recentsHidden);
        }
    }

    public static void hideRecents(boolean on) {
        recentsHidden = on;
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        shown.runOnUiThread(() -> guardRecents(shown));
    }

    static void setResumed(boolean on) {
        resumed = on;
        if (nativesReady) {
            resumedChanged(on);
        }
    }

    static void setFocused(boolean on) {
        focused = on;
        if (nativesReady) {
            focusChanged(on);
        }
    }

    public static boolean focused() {
        return focused;
    }

    // Held under the same lock as a tap's delivery, so a tap during startup is either held or delivered.
    public static synchronized void nativesRegistered() {
        nativesReady = true;
        followKeyboard(app.getResources().getConfiguration());
    }

    static void followKeyboard(Configuration config) {
        if (nativesReady) {
            hardwareKeyboardChanged(config.hardKeyboardHidden == Configuration.HARDKEYBOARDHIDDEN_NO);
        }
    }

    static synchronized void openNotice(Context context, Intent intent) {
        if (!nativesReady) {
            hold(context, intent);
            return;
        }
        if (Shade.ACTION_ANSWER.equals(intent.getAction())) {
            callAnswered();
            return;
        }
        String account = intent.getStringExtra(Shade.EXTRA_ACCOUNT);
        String peer = intent.getStringExtra(Shade.EXTRA_PEER);
        if (account != null && peer != null) {
            conversationOpened(account, peer);
        }
    }

    static synchronized void openLink(Context context, String link) {
        if (!nativesReady) {
            holdLink(context, link);
            return;
        }
        linkOpened(link);
    }

    public static void conversationShown(String account, String peer) {
        shown = peer.isEmpty() ? new String[0] : new String[] {account, peer};
    }

    static String[] shownConversation() {
        return shown;
    }

    public static boolean resumed() {
        return resumed;
    }

    public static boolean fingerprintReady() {
        return app.getSystemService(BiometricManager.class).canAuthenticate(FINGERPRINT)
            == BiometricManager.BIOMETRIC_SUCCESS;
    }

    private static BiometricPrompt.AuthenticationCallback answering(Consumer<Boolean> answer) {
        return new BiometricPrompt.AuthenticationCallback() {
            @Override
            public void onAuthenticationSucceeded(BiometricPrompt.AuthenticationResult result) {
                answer.accept(true);
            }

            @Override
            public void onAuthenticationError(int code, CharSequence message) {
                answer.accept(false);
            }
        };
    }

    private static Consumer<Boolean> once(Consumer<Boolean> answer) {
        AtomicBoolean given = new AtomicBoolean(false);
        return ok -> {
            if (given.compareAndSet(false, true)) {
                answer.accept(ok);
            }
        };
    }

    public static void askFingerprint(String title, String usePassword) {
        Activity shown = window.get();
        if (shown == null) {
            fingerprintAnswered(false);
            return;
        }
        Consumer<Boolean> answer = once(Window::fingerprintAnswered);
        shown.runOnUiThread(() -> new BiometricPrompt.Builder(shown)
            .setTitle(title)
            .setAllowedAuthenticators(FINGERPRINT)
            .setNegativeButton(usePassword, shown.getMainExecutor(), (dialog, which) -> answer.accept(false))
            .build()
            .authenticate(new CancellationSignal(), shown.getMainExecutor(), answering(answer)));
    }

    public static boolean confirmOwner(String title) {
        Activity shown = window.get();
        if (shown == null || app.getSystemService(BiometricManager.class).canAuthenticate(OWNER)
                != BiometricManager.BIOMETRIC_SUCCESS) {
            return false;
        }
        Consumer<Boolean> answer = once(Window::ownerConfirmed);
        shown.runOnUiThread(() -> new BiometricPrompt.Builder(shown)
            .setTitle(title)
            .setAllowedAuthenticators(OWNER)
            .build()
            .authenticate(new CancellationSignal(), shown.getMainExecutor(), answering(answer)));
        return true;
    }

    public static void allowScreenCapture(boolean on) {
        captureAllowed = on;
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        shown.runOnUiThread(() -> guardCapture(shown));
    }

    // Only while a call rings or runs: the app is not to be read over the lock screen otherwise.
    public static void overLockScreen(boolean on) {
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        shown.runOnUiThread(() -> {
            shown.setShowWhenLocked(on);
            shown.setTurnScreenOn(on);
        });
    }

    // The window keeps its size under the keyboard, so the content is told how much it covers.
    public static void followKeyboard() {
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        shown.runOnUiThread(() -> {
            View frame = shown.getWindow().getDecorView();
            frame.setOnApplyWindowInsetsListener((view, insets) -> {
                int keyboard = insets.getInsets(WindowInsets.Type.ime()).bottom;
                int bars = insets.getInsets(WindowInsets.Type.navigationBars()).bottom;
                keyboardCovers(Math.max(0, keyboard - bars));
                android.graphics.Insets gestures = insets.getInsets(WindowInsets.Type.systemGestures());
                gestureLeft = gestures.left;
                gestureRight = gestures.right;
                return view.onApplyWindowInsets(insets);
            });
            frame.requestApplyInsets();
        });
    }

    // A touch that starts this close to a side may be the system's back gesture, in pixels.
    public static int gestureEdgeLeft() {
        return gestureLeft;
    }

    public static int gestureEdgeRight() {
        return gestureRight;
    }

    // The system keeps the night mode for the app and draws the next launch screen with it.
    public static void paintSystemBars(boolean light, int color) {
        Activity shown = window.get();
        if (shown == null) {
            return;
        }
        shown.getSystemService(UiModeManager.class).setApplicationNightMode(
            light ? UiModeManager.MODE_NIGHT_NO : UiModeManager.MODE_NIGHT_YES);
        shown.runOnUiThread(() -> {
            android.view.Window frame = shown.getWindow();
            frame.setStatusBarColor(color);
            frame.setNavigationBarColor(color);
            frame.getInsetsController().setSystemBarsAppearance(light ? LIGHT_BARS : 0, LIGHT_BARS);
        });
    }

    // The rest of the app is behind the lock: leaving the call screen asks for the unlock first.
    public static void dismissKeyguard() {
        Activity shown = window.get();
        if (shown == null) {
            unlocked();
            return;
        }
        shown.runOnUiThread(() -> {
            KeyguardManager keyguard = shown.getSystemService(KeyguardManager.class);
            if (!keyguard.isKeyguardLocked()) {
                unlocked();
                return;
            }
            keyguard.requestDismissKeyguard(shown, new KeyguardManager.KeyguardDismissCallback() {
                @Override
                public void onDismissSucceeded() {
                    unlocked();
                }
            });
        });
    }

    public static void clearMessages() {
        Shade.clearMessages(app);
    }

    public static boolean backgroundRestricted() {
        return !app.getSystemService(PowerManager.class)
            .isIgnoringBatteryOptimizations(app.getPackageName());
    }

    // The description is not the content: reading it raises no "pasted from your clipboard".
    public static boolean clipboardOffers(boolean pictures) {
        ClipboardManager board = app.getSystemService(ClipboardManager.class);
        if (board == null || !board.hasPrimaryClip()) {
            return false;
        }
        ClipDescription about = board.getPrimaryClipDescription();
        return about != null
            && (about.hasMimeType("text/*") || (pictures && about.hasMimeType("image/*")));
    }

    public static boolean clipboardHasPicture() {
        ClipboardManager board = app.getSystemService(ClipboardManager.class);
        ClipDescription about = board == null ? null : board.getPrimaryClipDescription();
        return about != null && about.hasMimeType(PICTURE_MIME);
    }

    // Android's clipboard carries an address, not bytes: the picture is lent by content URI.
    public static boolean copyPicture(byte[] bytes, String suffix) {
        File dir = new File(app.getFilesDir(), CLIPBOARD_DIR);
        if (!dir.isDirectory() && !dir.mkdirs()) {
            return false;
        }
        if (!deleteCopiedPictures(dir)) {
            return false;
        }
        File file = new File(dir, CLIPBOARD_PICTURE + suffix);
        try (FileOutputStream out = new FileOutputStream(file)) {
            out.write(bytes);
        } catch (IOException written) {
            return false;
        }
        Uri uri = FileProvider.getUriForFile(app, app.getPackageName() + FILE_PROVIDER, file);
        app.getSystemService(ClipboardManager.class)
            .setPrimaryClip(ClipData.newUri(app.getContentResolver(), CLIPBOARD_PICTURE, uri));
        return true;
    }

    public static boolean forgetCopiedPictures() {
        return deleteCopiedPictures(new File(app.getFilesDir(), CLIPBOARD_DIR));
    }

    private static boolean deleteCopiedPictures(File dir) {
        File[] kept = dir.listFiles();
        if (kept == null) {
            return !dir.exists();
        }
        for (File file : kept) {
            if (!file.delete()) {
                return false;
            }
        }
        return true;
    }

    public static String clipboardPicture() {
        ClipboardManager board = app.getSystemService(ClipboardManager.class);
        ClipData clip = board == null ? null : board.getPrimaryClip();
        if (clip == null || !clip.getDescription().hasMimeType(PICTURE_MIME)) {
            return "";
        }
        for (int i = 0; i < clip.getItemCount(); ++i) {
            Uri uri = clip.getItemAt(i).getUri();
            if (uri != null) {
                return uri.toString();
            }
        }
        return "";
    }

    public static void holdFeedback() {
        Activity activity = window.get();
        if (activity == null) {
            return;
        }
        activity.runOnUiThread(() -> activity.getWindow().getDecorView()
            .performHapticFeedback(HapticFeedbackConstants.LONG_PRESS));
    }

    public static void tapFeedback() {
        Activity activity = window.get();
        if (activity == null) {
            return;
        }
        activity.runOnUiThread(() -> activity.getWindow().getDecorView()
            .performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP));
    }

    public static boolean fullScreenCallsRestricted() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
            && !app.getSystemService(NotificationManager.class).canUseFullScreenIntent();
    }

    public static void openFullScreenCallsSettings() {
        app.startActivity(new Intent(Settings.ACTION_MANAGE_APP_USE_FULL_SCREEN_INTENT,
                Uri.parse("package:" + app.getPackageName()))
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }

    public static boolean linksHandled() throws PackageManager.NameNotFoundException {
        DomainVerificationUserState state = app.getSystemService(DomainVerificationManager.class)
            .getDomainVerificationUserState(app.getPackageName());
        if (state == null || !state.isLinkHandlingAllowed()) {
            return false;
        }
        Integer chosen = state.getHostToStateMap().get(LINK_HOST);
        return chosen != null && chosen != DomainVerificationUserState.DOMAIN_STATE_NONE;
    }

    public static void openLinkSettings() {
        app.startActivity(new Intent(Settings.ACTION_APP_OPEN_BY_DEFAULT_SETTINGS,
                Uri.parse("package:" + app.getPackageName()))
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }

    public static void openBackgroundSettings() {
        app.startActivity(new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS,
                Uri.parse("package:" + app.getPackageName()))
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }

    public static void askNotifications() {
        Activity shown = window.get();
        if (shown != null && Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
            && shown.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                != PackageManager.PERMISSION_GRANTED) {
            shown.requestPermissions(
                new String[] {Manifest.permission.POST_NOTIFICATIONS}, ASK_NOTIFICATIONS);
        }
    }

    // Written before Qt starts: what a notice was tapped for waits for the window to come up.
    static void hold(Context context, Intent intent) {
        if (intent == null) {
            return;
        }
        String account = intent.getStringExtra(Shade.EXTRA_ACCOUNT);
        String peer = intent.getStringExtra(Shade.EXTRA_PEER);
        boolean answer = Shade.ACTION_ANSWER.equals(intent.getAction());
        if (!answer && (account == null || peer == null)) {
            return;
        }
        holdConversation(context, account, peer, answer);
    }

    static void holdConversation(Context context, String account, String peer, boolean answer) {
        if (!context.getSharedPreferences(HELD, Context.MODE_PRIVATE).edit()
                .putString(Shade.EXTRA_ACCOUNT, account)
                .putString(Shade.EXTRA_PEER, peer)
                .putBoolean(HELD_ANSWER, answer)
                .commit()) {
            throw new IllegalStateException("what a notice was tapped for was not kept");
        }
    }

    // The data of a VIEW intent from any app: it only opens the window it names.
    static void holdLink(Context context, String link) {
        if (!context.getSharedPreferences(HELD, Context.MODE_PRIVATE).edit()
                .putString(HELD_LINK, link)
                .commit()) {
            throw new IllegalStateException("the link the app was opened with was not kept");
        }
    }

    public static String takeHeldLink() {
        SharedPreferences held = app.getSharedPreferences(HELD, Context.MODE_PRIVATE);
        String link = held.getString(HELD_LINK, "");
        if (!held.edit().remove(HELD_LINK).commit()) {
            throw new IllegalStateException("the link the app was opened with was not cleared");
        }
        return link;
    }

    public static String[] takeHeldConversation() {
        SharedPreferences held = app.getSharedPreferences(HELD, Context.MODE_PRIVATE);
        String account = held.getString(Shade.EXTRA_ACCOUNT, null);
        String peer = held.getString(Shade.EXTRA_PEER, null);
        if (!held.edit().remove(Shade.EXTRA_ACCOUNT).remove(Shade.EXTRA_PEER).commit()) {
            throw new IllegalStateException("the chat a notice was tapped for was not cleared");
        }
        if (account == null || peer == null) {
            return new String[0];
        }
        return new String[] {account, peer};
    }

    public static boolean takeHeldAnswer() {
        SharedPreferences held = app.getSharedPreferences(HELD, Context.MODE_PRIVATE);
        boolean answer = held.getBoolean(HELD_ANSWER, false);
        if (!held.edit().remove(HELD_ANSWER).commit()) {
            throw new IllegalStateException("the call a notice was answered for was not cleared");
        }
        return answer;
    }
}
