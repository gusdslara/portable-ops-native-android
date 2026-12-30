#!/usr/bin/env python3
"""Lay the gl-updater module's manifest over an app manifest, for APKs packed without Gradle.

    android-updater-manifest.py <app manifest> <gl-updater manifest> <application id> <updater app id> <output> [--disabled]

build_apk.sh links one manifest with aapt2 and has no manifest merger, so the
updater's permissions and components (packaging/android/gl-updater, kept in
sync with apps-hub/tools/sync-android.sh) are copied in here: permissions the
app does not already ask for go before <application>, the provider, service
and receiver plus the APP_ID meta-data go at the end of it. ${applicationId}
becomes the application id, as Gradle's merger would make it. --disabled turns
the updater off, for a personal build (./build-with-rom.sh) that the public
version must not replace.
"""

import re
import sys


def main() -> None:
    app_path, lib_path, application_id, updater_id, out_path = sys.argv[1:6]
    disabled = sys.argv[6:] == ["--disabled"]
    app = open(app_path, encoding="utf-8").read()
    lib = open(lib_path, encoding="utf-8").read().replace("${applicationId}", application_id)

    have = set(re.findall(r'<uses-permission\b[^>]*android:name="([^"]+)"', app))
    permissions = [
        p for p in re.findall(r"<uses-permission\b[^>]*/>", lib)
        if re.search(r'android:name="([^"]+)"', p).group(1) not in have
    ]
    inner = re.search(r"<application>(.*)</application>", lib, re.S).group(1).strip("\n")
    meta = ('        <meta-data android:name="pro.gustavolara.apps.APP_ID" android:value="%s" />' % updater_id)
    if disabled:
        meta += '\n        <meta-data android:name="pro.gustavolara.apps.ENABLED" android:value="false" />'

    if permissions:
        app = re.sub(r"(\n[ \t]*)<application\b",
                     lambda m: "".join(m.group(1) + p for p in permissions) + "\n" + m.group(0), app, count=1)
    app = app.replace("</application>",
                      "    <!-- gl-updater: automatic updates and notices from apps.gustavolara.pro. -->\n"
                      + meta + "\n" + inner + "\n    </application>", 1)
    open(out_path, "w", encoding="utf-8").write(app)


if __name__ == "__main__":
    main()
