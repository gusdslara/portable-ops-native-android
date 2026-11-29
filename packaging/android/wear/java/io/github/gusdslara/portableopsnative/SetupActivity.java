package io.github.gusdslara.portableopsnative;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.view.ViewGroup;
import android.view.WindowManager;

import io.github.teamgdb.portablekit.GameActivity;

import java.io.File;

/**
 * The watch app's entry point. With the game's .iso in the files folder it opens the game at
 * once; without one it shows the transfer screen: a QR code with the address of an upload page
 * on the same Wi-Fi, or of the watch's own network when there is no Wi-Fi. A foreground service
 * (RomInbox.KeepAlive) keeps the upload going while the watch locks or dims. The game starts as
 * soon as the image is in place, or when the screen comes back on if it arrived with the screen
 * off (Android does not let an app open an activity from the background).
 */
public class SetupActivity extends Activity {
    private RomInbox inbox;
    private boolean resumed;
    private boolean startPending;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        File dir = getExternalFilesDir(null);
        if (RomInboxConfig.installedImage(dir) != null) {
            startGame();
            return;
        }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        RomTransferView view = new RomTransferView(this);
        setContentView(view, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        RomInboxConfig.init(this);
        inbox = new RomInbox(this, dir, view.listener(file -> {
            if (inbox != null) inbox.stop();
            inbox = null;
            // Let the page see "done" first.
            view.postDelayed(() -> {
                if (resumed) startGame(); else startPending = true;
            }, 1200);
        }));
        view.bind(inbox);
        inbox.start();
    }

    private void startGame() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    @Override
    protected void onResume() {
        super.onResume();
        resumed = true;
        if (startPending) {
            startPending = false;
            startGame();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        resumed = false;
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(requestCode, permissions, results);
        if (inbox != null) inbox.onRequestPermissionsResult(requestCode, permissions, results);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (inbox != null) {
            inbox.stop();
            inbox = null;
        }
    }
}
