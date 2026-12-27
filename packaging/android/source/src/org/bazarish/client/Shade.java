// Bazarish project (c) 2026
package org.bazarish.client;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Person;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ShortcutInfo;
import android.content.pm.ShortcutManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.Icon;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.media.Ringtone;
import android.media.RingtoneManager;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.Process;
import android.os.SystemClock;
import android.os.VibrationAttributes;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.os.ResultReceiver;
import android.provider.Settings;
import android.service.notification.StatusBarNotification;

import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class Shade {
    static final String CHANNEL_PRESENCE = "status";
    static final String CHANNEL_MESSAGES = "messages";
    // A channel keeps its sound for good, so the phone's own sound takes a channel of its own.
    static final String CHANNEL_SYSTEM_MESSAGES = "system_messages";
    static final String CHANNEL_REACTIONS = "reactions";
    static final String CHANNEL_CALLS = "calls";
    static final String EXTRA_ACCOUNT = "org.bazarish.client.account";
    static final String EXTRA_PEER = "org.bazarish.client.peer";
    static final String EXTRA_LISTENER = "org.bazarish.client.listener";
    static final String EXTRA_REFUSAL = "org.bazarish.client.refusal";
    private static final int CORE_LISTENS = 0;
    static final int CORE_REFUSED = 1;
    static final String ACTION_ANSWER = "org.bazarish.client.ANSWER";
    static final String ACTION_RING = "org.bazarish.client.RING";
    static final String ACTION_DECLINE = "org.bazarish.client.DECLINE";
    static final String ACTION_MARK_READ = "org.bazarish.client.MARK_READ";
    static final String ACTION_ALONE = "org.bazarish.client.ALONE";
    // Not exported: what a notice asks of the window cannot come from another app.
    static final String NOTICE_ENTRY = "org.bazarish.client.NoticeEntry";
    static final int PRESENCE_ID = 1;
    private static final int CALL_ID = 2;
    private static final int MESSAGE_ID = 3;
    private static final int ANSWER_REQUEST = 1;
    private static final int RING_REQUEST = 2;
    private static final long WAKE_MILLIS = 3000;
    private static MediaPlayer ring = null;
    private static AudioFocus ringFocus = null;
    private static Vibrator buzzing = null;
    private static final long RING_PULSE_MILLIS = 800;
    private static final long RING_PAUSE_MILLIS = 800;
    private static final int REPEAT_FROM_START = 0;
    private static final int NO_REPEAT = -1;
    private static final long MESSAGE_PULSE_MILLIS = 250;
    private static final long MESSAGE_GAP_MILLIS = 250;
    private static long lastBuzzAt = 0;
    private static final long REACTION_PULSE_MILLIS = 60;
    private static Ringtone systemRing = null;
    private static volatile boolean systemSounds = false;

    static Context app;
    static String line = "";
    static volatile boolean presenceHidden = false;
    private static boolean listening = false;
    private static String refusal = null;
    private static boolean windowAwaited = false;
    private static int lastStart = 0;
    private static final List<ResultReceiver> waiting = new ArrayList<>();
    private static boolean nativesReady = false;
    private static final List<Intent> heldActions = new ArrayList<>();

    static native void callDeclined();
    static native void markRead(String account, String peer);
    static native void networkChanged();
    static native void networkLost();
    static native void screenChanged(boolean on);
    static native void startedAlone();

    private Shade() {}

    static synchronized void started(int startId) {
        lastStart = startId;
    }

    // A window waits for this before it connects: the core answers once its socket listens.
    static synchronized void whenListening(ResultReceiver receiver) {
        windowAwaited = true;
        if (listening || refusal != null) {
            answer(receiver);
            return;
        }
        waiting.add(receiver);
    }

    private static void answer(ResultReceiver receiver) {
        if (refusal == null) {
            receiver.send(CORE_LISTENS, null);
            return;
        }
        Bundle why = new Bundle();
        why.putString(EXTRA_REFUSAL, refusal);
        receiver.send(CORE_REFUSED, why);
    }

    private static void answerWaiting() {
        for (ResultReceiver receiver : waiting) {
            answer(receiver);
        }
        waiting.clear();
    }

    public static synchronized void windowArrived() {
        windowAwaited = false;
    }

    // The system refuses the stop while a start is on its way here, so no ask dies with this process.
    public static synchronized void leaveIfAlone() {
        if (windowAwaited || !BazarishService.running.get().stopSelfResult(lastStart)) {
            return;
        }
        app.getSystemService(NotificationManager.class).cancelAll();
        Process.killProcess(Process.myPid());
    }

    public static synchronized void listening() {
        listening = true;
        answerWaiting();
    }

    public static synchronized void refuse(String why) {
        refusal = why;
        answerWaiting();
        leaveIfRefused();
    }

    // Stopped before the process ends, or the system would bring the service back to be refused again.
    static synchronized void leaveIfRefused() {
        if (refusal != null && BazarishService.running.get().stopSelfResult(lastStart)) {
            Process.killProcess(Process.myPid());
        }
    }

    // A button of a notice can start this process anew, before Qt has said what it answers to.
    static synchronized void act(Intent action) {
        if (!nativesReady) {
            heldActions.add(action);
            return;
        }
        run(action);
    }

    public static synchronized void nativesRegistered() {
        nativesReady = true;
        for (Intent action : heldActions) {
            run(action);
        }
        heldActions.clear();
        ConnectivityManager connectivity = app.getSystemService(ConnectivityManager.class);
        if (connectivity.getActiveNetwork() == null) {
            networkLost();
        }
        connectivity.registerDefaultNetworkCallback(new DefaultNetwork());
        IntentFilter screen = new IntentFilter(Intent.ACTION_SCREEN_ON);
        screen.addAction(Intent.ACTION_SCREEN_OFF);
        app.registerReceiver(new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {
                screenChanged(Intent.ACTION_SCREEN_ON.equals(intent.getAction()));
            }
        }, screen);
        screenChanged(app.getSystemService(PowerManager.class).isInteractive());
    }

    // VALIDATED is left out: a network that blocks the platform's probe can still carry I2P.
    private static final class DefaultNetwork extends ConnectivityManager.NetworkCallback {
        private Network current = null;
        private boolean usable = false;

        @Override
        public void onAvailable(Network network) {
            current = network;
            usable = true;
            networkChanged();
        }

        @Override
        public void onCapabilitiesChanged(Network network, NetworkCapabilities capabilities) {
            if (!network.equals(current)) {
                return;
            }
            boolean now = capabilities.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET);
            if (now == usable) {
                return;
            }
            usable = now;
            if (now) {
                networkChanged();
            } else {
                networkLost();
            }
        }

        @Override
        public void onLost(Network network) {
            if (!network.equals(current)) {
                return;
            }
            current = null;
            usable = false;
            networkLost();
        }
    }

    private static void run(Intent action) {
        if (ACTION_DECLINE.equals(action.getAction())) {
            callDeclined();
        } else if (ACTION_MARK_READ.equals(action.getAction())) {
            String account = action.getStringExtra(EXTRA_ACCOUNT);
            String peer = action.getStringExtra(EXTRA_PEER);
            clearMessage(account, peer);
            markRead(account, peer);
        } else if (ACTION_ALONE.equals(action.getAction())) {
            startedAlone();
        }
    }

    public static void show(String presence, String messages, String reactions, String calls,
            String presenceLine, boolean system) {
        line = presenceLine;
        systemSounds = system;
        NotificationManager manager = app.getSystemService(NotificationManager.class);
        presenceChannel(app, presence);
        NotificationChannel messagesChannel = system
            ? new NotificationChannel(CHANNEL_SYSTEM_MESSAGES, messages,
                NotificationManager.IMPORTANCE_HIGH)
            : sounding(CHANNEL_MESSAGES, messages, NotificationManager.IMPORTANCE_HIGH, "notify");
        // Felt as the phone's own setting for notification vibration decides.
        messagesChannel.enableVibration(true);
        manager.createNotificationChannel(messagesChannel);
        manager.deleteNotificationChannel(system ? CHANNEL_MESSAGES : CHANNEL_SYSTEM_MESSAGES);
        NotificationChannel reactionsChannel = new NotificationChannel(
            CHANNEL_REACTIONS, reactions, NotificationManager.IMPORTANCE_DEFAULT);
        // A channel's sound turns into vibration in vibrate mode: the chime is played here instead.
        reactionsChannel.setSound(null, null);
        reactionsChannel.enableVibration(false);
        manager.createNotificationChannel(reactionsChannel);
        NotificationChannel callsChannel = new NotificationChannel(
            CHANNEL_CALLS, calls, NotificationManager.IMPORTANCE_HIGH);
        // The ring is played on the ring stream for as long as the call rings.
        callsChannel.setSound(null, null);
        manager.createNotificationChannel(callsChannel);
        if (!presenceHidden) {
            manager.notify(PRESENCE_ID, BazarishService.presence(app));
        }
    }

    // Low importance is what Android draws collapsed until it is pulled open.
    static void presenceChannel(Context context, String name) {
        NotificationChannel channel = new NotificationChannel(
            CHANNEL_PRESENCE, name, NotificationManager.IMPORTANCE_LOW);
        channel.setShowBadge(false);
        context.getSystemService(NotificationManager.class).createNotificationChannel(channel);
    }

    private static String messagesChannel() {
        return systemSounds ? CHANNEL_SYSTEM_MESSAGES : CHANNEL_MESSAGES;
    }

    public static void notifyMessage(String account, String peer, String title, String body,
            boolean reaction, String markReadLabel, String lockScreenTitle, byte[] picture,
            String ownName) {
        String tag = account + "/" + peer;
        String channel = reaction ? CHANNEL_REACTIONS : messagesChannel();
        Notification onLockScreen = new Notification.Builder(app, channel)
            .setSmallIcon(R.drawable.ic_notification)
            .setContentTitle(lockScreenTitle)
            .setCategory(Notification.CATEGORY_MESSAGE)
            .build();
        Notification.Builder built = new Notification.Builder(app, channel)
            .setSmallIcon(R.drawable.ic_notification)
            .setVisibility(Notification.VISIBILITY_PRIVATE)
            .setPublicVersion(onLockScreen)
            .setContentTitle(title)
            .setContentText(body)
            .setStyle(new Notification.BigTextStyle().bigText(body))
            .setCategory(Notification.CATEGORY_MESSAGE)
            .setContentIntent(opening(account, peer))
            // A group of its own: the system would fold the chats into one notice.
            .setGroup(tag)
            .setAutoCancel(true);
        if (picture.length > 0) {
            showSender(built, tag, account, peer, title, body, picture, ownName);
        }
        if (!reaction && !peer.isEmpty()) {
            built.addAction(new Notification.Action.Builder(
                    Icon.createWithResource(app, R.drawable.ic_notification), markReadLabel,
                    BazarishService.markingRead(app, account, peer))
                .setSemanticAction(Notification.Action.SEMANTIC_ACTION_MARK_AS_READ)
                .build());
        }
        Notification shown = built.build();
        if (reaction && systemSounds) {
            buzzForReaction();
        } else if (reaction) {
            chimeForReaction();
        }
        app.getSystemService(NotificationManager.class)
            .notify(tag, MESSAGE_ID, shown);
        if (shown.getShortcutId() != null) {
            // The posted notice keeps the shortcut cached; off the dynamic list, no launcher lists the chat.
            app.getSystemService(ShortcutManager.class)
                .removeDynamicShortcuts(Collections.singletonList(shown.getShortcutId()));
        }
        if (mayInterrupt(channel)) {
            wakeScreen();
        }
    }

    // The system draws a sender's picture in place of the app's only for a conversation, which a shortcut names.
    private static void showSender(Notification.Builder built, String tag, String account,
            String peer, String title, String body, byte[] picture, String ownName) {
        Bitmap decoded = BitmapFactory.decodeByteArray(picture, 0, picture.length);
        if (decoded == null) {
            throw new IllegalArgumentException("the sender's picture does not decode");
        }
        Icon avatar = Icon.createWithBitmap(decoded);
        Person sender = new Person.Builder().setKey(peer).setName(title).setIcon(avatar).build();
        built.setStyle(unread(tag, ownName).addMessage(body, System.currentTimeMillis(), sender));
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            built.setLargeIcon(avatar);
            return;
        }
        ShortcutInfo conversation = new ShortcutInfo.Builder(app, tag)
            .setShortLabel(title)
            .setIcon(avatar)
            .setPerson(sender)
            .setLongLived(true)
            .setIntent(notice().setAction(Intent.ACTION_VIEW)
                .putExtra(EXTRA_ACCOUNT, account)
                .putExtra(EXTRA_PEER, peer))
            .build();
        app.getSystemService(ShortcutManager.class).pushDynamicShortcut(conversation);
        built.setShortcutId(tag);
    }

    // What the chat's notice holds already: a new message joins it instead of taking its place.
    private static Notification.MessagingStyle unread(String tag, String ownName) {
        for (StatusBarNotification shown
                : app.getSystemService(NotificationManager.class).getActiveNotifications()) {
            if (shown.getId() != MESSAGE_ID || !tag.equals(shown.getTag())) {
                continue;
            }
            Notification.Style held
                = Notification.Builder.recoverBuilder(app, shown.getNotification()).getStyle();
            // A notice that hides its sender is a plain one.
            if (held instanceof Notification.MessagingStyle) {
                return (Notification.MessagingStyle) held;
            }
        }
        return new Notification.MessagingStyle(new Person.Builder().setName(ownName).build());
    }

    // A message lights a sleeping screen for a moment, as a phone call's would.
    @SuppressWarnings("deprecation")
    private static void wakeScreen() {
        PowerManager power = app.getSystemService(PowerManager.class);
        if (power.isInteractive()) {
            return;
        }
        power.newWakeLock(PowerManager.SCREEN_DIM_WAKE_LOCK | PowerManager.ACQUIRE_CAUSES_WAKEUP,
            "bazarish:message").acquire(WAKE_MILLIS);
    }

    public static void notifyCall(String account, String peer, String title, String body,
            byte[] picture) {
        Person caller = new Person.Builder()
            .setName(title)
            .setIcon(Icon.createWithData(picture, 0, picture.length))
            .setImportant(true)
            .build();
        PendingIntent answer = PendingIntent.getActivity(app, ANSWER_REQUEST,
            notice().setAction(ACTION_ANSWER)
                .addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_NEW_TASK),
            PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        PendingIntent ringing = PendingIntent.getActivity(app, RING_REQUEST,
            notice().setAction(ACTION_RING)
                .putExtra(EXTRA_ACCOUNT, account)
                .putExtra(EXTRA_PEER, peer)
                .addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_NEW_TASK),
            PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        Notification shown = new Notification.Builder(app, CHANNEL_CALLS)
            .setSmallIcon(R.drawable.ic_notification)
            .setContentText(body)
            .setStyle(Notification.CallStyle.forIncomingCall(
                caller, BazarishService.declining(app), answer))
            .setCategory(Notification.CATEGORY_CALL)
            .setContentIntent(ringing)
            .setFullScreenIntent(ringing, true)
            .setOngoing(true)
            .build();
        app.getSystemService(NotificationManager.class).notify(CALL_ID, shown);
    }

    // Android keeps the microphone open in the background only for a microphone service.
    public static void callTalking(boolean on) {
        BazarishService.talking = on;
        BazarishService service = BazarishService.running.get();
        if (service != null) {
            service.comeForward();
        }
    }

    public static void startRinging() {
        if (ringFocus != null) {
            return;
        }
        ringFocus = AudioFocus.forRinging(app);
        if (systemSounds) {
            ringWithPhoneRingtone();
            return;
        }
        ring = new MediaPlayer();
        ring.setAudioAttributes(new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_NOTIFICATION_RINGTONE)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
            .build());
        ring.setLooping(true);
        try {
            ring.setDataSource(app, rawSound("ringtone"));
            ring.prepare();
        } catch (IOException e) {
            throw new IllegalStateException("the ringtone did not load", e);
        }
        ring.start();
        vibrateForRinging();
    }

    // The phone's own ringtone; with none set the call is felt only.
    private static void ringWithPhoneRingtone() {
        systemRing = RingtoneManager.getRingtone(app, Settings.System.DEFAULT_RINGTONE_URI);
        if (systemRing != null) {
            systemRing.setAudioAttributes(new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_NOTIFICATION_RINGTONE)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build());
            systemRing.setLooping(true);
            systemRing.play();
        }
        vibrateForRinging();
    }

    // Ringtone usage: the phone's call vibration setting and ringer mode decide.
    private static void vibrateForRinging() {
        Vibrator vibrator = app.getSystemService(VibratorManager.class).getDefaultVibrator();
        if (!vibrator.hasVibrator()) {
            return;
        }
        VibrationEffect pulse = VibrationEffect.createWaveform(
            new long[] {0, RING_PULSE_MILLIS, RING_PAUSE_MILLIS}, REPEAT_FROM_START);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            vibrator.vibrate(
                pulse, VibrationAttributes.createForUsage(VibrationAttributes.USAGE_RINGTONE));
        } else {
            vibrator.vibrate(pulse, new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_NOTIFICATION_RINGTONE)
                .build());
        }
        buzzing = vibrator;
    }

    // Asked as a notice on this channel would be: the user's setting for it and Do not disturb.
    private static boolean mayInterrupt(String channelId) {
        NotificationManager manager = app.getSystemService(NotificationManager.class);
        return manager.areNotificationsEnabled()
            && manager.getNotificationChannel(channelId).getImportance()
                >= NotificationManager.IMPORTANCE_DEFAULT
            && manager.getCurrentInterruptionFilter() == NotificationManager.INTERRUPTION_FILTER_ALL;
    }

    // A message that lands while the window is in front is felt instead of shown.
    public static void buzzForMessage() {
        NotificationManager manager = app.getSystemService(NotificationManager.class);
        if (!mayInterrupt(messagesChannel())
                || !manager.getNotificationChannel(messagesChannel()).shouldVibrate()) {
            return;
        }
        long buzzMillis = MESSAGE_PULSE_MILLIS + MESSAGE_GAP_MILLIS + MESSAGE_PULSE_MILLIS;
        long now = SystemClock.elapsedRealtime();
        if (now - lastBuzzAt < buzzMillis) {
            return;
        }
        lastBuzzAt = now;
        Vibrator vibrator = app.getSystemService(VibratorManager.class).getDefaultVibrator();
        VibrationEffect pulses = VibrationEffect.createWaveform(
            new long[] {0, MESSAGE_PULSE_MILLIS, MESSAGE_GAP_MILLIS, MESSAGE_PULSE_MILLIS}, NO_REPEAT);
        // Notification usage: the phone's notification vibration setting and ringer mode apply.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            vibrator.vibrate(
                pulses, VibrationAttributes.createForUsage(VibrationAttributes.USAGE_NOTIFICATION));
        } else {
            vibrator.vibrate(pulses, new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_NOTIFICATION)
                .build());
        }
    }

    private static void buzzForReaction() {
        if (!mayInterrupt(CHANNEL_REACTIONS)) {
            return;
        }
        Vibrator vibrator = app.getSystemService(VibratorManager.class).getDefaultVibrator();
        VibrationEffect pulse = VibrationEffect.createOneShot(
            REACTION_PULSE_MILLIS, VibrationEffect.DEFAULT_AMPLITUDE);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            vibrator.vibrate(
                pulse, VibrationAttributes.createForUsage(VibrationAttributes.USAGE_NOTIFICATION));
        } else {
            vibrator.vibrate(pulse, new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_NOTIFICATION)
                .build());
        }
    }

    // Played on the notification stream, which the ringer mode silences.
    private static void chimeForReaction() {
        if (!mayInterrupt(CHANNEL_REACTIONS)) {
            return;
        }
        MediaPlayer chime = new MediaPlayer();
        chime.setAudioAttributes(new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_NOTIFICATION)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
            .build());
        chime.setOnCompletionListener(MediaPlayer::release);
        try {
            chime.setDataSource(app, rawSound("reaction"));
            chime.prepare();
        } catch (IOException e) {
            chime.release();
            throw new IllegalStateException("the reaction sound did not load", e);
        }
        chime.start();
    }

    public static void stopRinging() {
        if (ring != null) {
            ring.stop();
            ring.release();
            ring = null;
        }
        if (systemRing != null) {
            systemRing.stop();
            systemRing = null;
        }
        if (buzzing != null) {
            buzzing.cancel();
            buzzing = null;
        }
        if (ringFocus != null) {
            ringFocus.release();
            ringFocus = null;
        }
    }

    public static void cancelCall() {
        app.getSystemService(NotificationManager.class).cancel(CALL_ID);
    }

    public static void clearMessage(String account, String peer) {
        app.getSystemService(NotificationManager.class).cancel(account + "/" + peer, MESSAGE_ID);
    }

    static void clearMessages(Context context) {
        NotificationManager manager = context.getSystemService(NotificationManager.class);
        for (StatusBarNotification shown : manager.getActiveNotifications()) {
            if (shown.getId() == MESSAGE_ID) {
                manager.cancel(shown.getTag(), MESSAGE_ID);
            }
        }
    }

    public static void stop() {
        app.getSystemService(NotificationManager.class).cancelAll();
        app.stopService(new Intent(app, BazarishService.class));
    }

    // By name: a channel keeps its sound for good, and a resource number moves between builds.
    private static Uri rawSound(String name) {
        return Uri.parse(ContentResolver.SCHEME_ANDROID_RESOURCE + "://" + app.getPackageName()
            + "/raw/" + name);
    }

    private static NotificationChannel sounding(String id, String name, int importance,
            String sound) {
        NotificationChannel channel = new NotificationChannel(id, name, importance);
        channel.setSound(rawSound(sound),
            new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_NOTIFICATION)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build());
        return channel;
    }

    private static Intent notice() {
        return new Intent().setComponent(new ComponentName(app, NOTICE_ENTRY));
    }

    private static PendingIntent opening(String account, String peer) {
        Intent open = notice()
            .putExtra(EXTRA_ACCOUNT, account)
            .putExtra(EXTRA_PEER, peer)
            .addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
        return PendingIntent.getActivity(app, (account + "/" + peer).hashCode(), open,
            PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }
}
