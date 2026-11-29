package io.github.gusdslara.portableopsnative;

import android.app.Activity;

/**
 * The other Wear OS ports also take the game over Bluetooth from a companion phone app. A UMD
 * image is about 1.4 GB, hours over Bluetooth, so this port only takes it over Wi-Fi or the
 * watch's own network, and the link does nothing. Kept so RomInbox stays the shared copy.
 */
final class RomLink {
    RomLink(Activity activity, RomInbox inbox) {}
    void start() {}
    void stop() {}
    void announce() {}
    void result(boolean ok, String msg) {}
}
