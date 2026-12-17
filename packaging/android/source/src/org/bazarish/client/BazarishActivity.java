// Bazarish project (c) 2026
package org.bazarish.client;

import android.content.Intent;
import android.content.res.Configuration;
import android.os.Bundle;
import android.os.Process;

import java.lang.ref.WeakReference;

import org.qtproject.qt.android.bindings.QtActivity;

public class BazarishActivity extends QtActivity {
    // QtActivityBase's key: a new process that restores it as true never starts Qt.
    private static final String QT_STARTED = "Started";
    private static final String SHOWN_ACCOUNT = "shownAccount";
    private static final String SHOWN_PEER = "shownPeer";
    private static final int ACCOUNT_AND_PEER = 2;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        Window.app = getApplicationContext();
        Window.window = new WeakReference<>(this);
        Window.guardCapture(this);
        Window.guardRecents(this);
        if (fromNotice(getIntent())) {
            Window.hold(this, getIntent());
            showForRinging(getIntent());
        } else if (savedInstanceState != null && savedInstanceState.getString(SHOWN_PEER) != null) {
            Window.holdConversation(this, savedInstanceState.getString(SHOWN_ACCOUNT),
                savedInstanceState.getString(SHOWN_PEER), false);
        }
        String link = linkOf(getIntent());
        if (link != null) {
            Window.holdLink(this, link);
        }
        super.onCreate(savedInstanceState);
    }

    @Override
    protected void onResume() {
        super.onResume();
        Window.setResumed(true);
    }

    @Override
    protected void onPause() {
        Window.setResumed(false);
        super.onPause();
    }

    @Override
    public void onConfigurationChanged(Configuration config) {
        super.onConfigurationChanged(config);
        Window.followKeyboard(config);
    }

    // Qt marks its window active only on a touch, so a system prompt's focus is followed here.
    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        Window.setFocused(hasFocus);
    }

    @Override
    protected void onSaveInstanceState(Bundle outState) {
        super.onSaveInstanceState(outState);
        String[] shown = Window.shownConversation();
        if (shown.length == ACCOUNT_AND_PEER) {
            outState.putString(SHOWN_ACCOUNT, shown[0]);
            outState.putString(SHOWN_PEER, shown[1]);
        }
    }

    @Override
    protected void onRestoreInstanceState(Bundle savedInstanceState) {
        savedInstanceState.remove(QT_STARTED);
        super.onRestoreInstanceState(savedInstanceState);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        String link = linkOf(intent);
        if (link != null) {
            Window.openLink(this, link);
            return;
        }
        if (!fromNotice(intent)) {
            return;
        }
        showForRinging(intent);
        Window.openNotice(this, intent);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == Window.PICK_PICTURES) {
            Window.picked(resultCode, data);
            return;
        }
        if (requestCode == Window.PICK_AVATAR) {
            Window.avatarChosen(resultCode, data);
            return;
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    private static String linkOf(Intent intent) {
        if (intent == null || !Intent.ACTION_VIEW.equals(intent.getAction())
            || intent.getData() == null) {
            return null;
        }
        return intent.getDataString();
    }

    private static boolean fromNotice(Intent intent) {
        return intent != null && intent.getComponent() != null
            && Shade.NOTICE_ENTRY.equals(intent.getComponent().getClassName());
    }

    // A ringing call is shown over the lock at once; the window learns of the call seconds later.
    private void showForRinging(Intent intent) {
        if (intent != null && Shade.ACTION_RING.equals(intent.getAction())) {
            setShowWhenLocked(true);
            setTurnScreenOn(true);
        }
    }

    // Qt cannot start twice in one process, and its teardown hangs; the core keeps the rest.
    @Override
    protected void onDestroy() {
        if (isChangingConfigurations()) {
            startActivity(Intent.makeRestartActivityTask(getComponentName()));
        }
        Process.killProcess(Process.myPid());
    }
}
