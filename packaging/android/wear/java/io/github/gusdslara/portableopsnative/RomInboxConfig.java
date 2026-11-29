package io.github.gusdslara.portableopsnative;

import android.content.Context;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.util.List;
import java.util.Locale;

/**
 * Game specific rules for the transfer: the player sends the .iso of their own Metal Gear Solid:
 * Portable Ops (USA) UMD. It is kept as po.iso in the app's files folder, where the game installs
 * from it on its first start and keeps reading it (install in place).
 */
final class RomInboxConfig {
    private RomInboxConfig() {}

    static final String GAME = "Portable Ops";
    static final int ACCENT = 0xFF9DB46B;
    static final String ACCEPT = ".iso,application/octet-stream";
    /** A UMD holds at most 1.8 GB. */
    static final long MAX_UPLOAD = 1900L << 20;
    static final boolean MULTI = false;
    static final String ISO_FILE = "po.iso";

    static void init(Context context) {}

    static String hint(String lang) {
        return "pt".equals(lang)
                ? "Envie o .iso do seu UMD de Metal Gear Solid: Portable Ops (PSP, USA, ULUS-10202). Arquivos .cso ou .zip não funcionam: extraia o .iso antes. São cerca de 1,4 GB; deixe esta página aberta até o fim."
                : "Send the .iso of your Metal Gear Solid: Portable Ops UMD (PSP, USA, ULUS-10202). .cso or .zip files do not work: extract the .iso first. It is about 1.4 GB; keep this page open until it finishes.";
    }

    static boolean wants(String name, long size) {
        String n = name == null ? "" : name.toLowerCase(Locale.ROOT);
        return n.endsWith(".iso") && size >= (64L << 20) && size <= MAX_UPLOAD;
    }

    static String refuseKey(String name, long size) { return "notRom"; }

    /** The staged file is renamed into place: no copy. */
    static long extraSpace(String name, long size) { return 64L << 20; }

    static File install(List<File> staged, File targetDir, RomInbox.Progress p) throws RomInbox.Refused {
        if (staged.isEmpty()) throw new RomInbox.Refused("notRom");
        File f = staged.get(0);
        File dest = new File(targetDir, ISO_FILE);
        try {
            if (!isPspGame(f)) throw new RomInbox.Refused("wrongGame");
            p.update(50);
            dest.delete();
            if (!f.renameTo(dest)) throw new RomInbox.Refused("cut");
        } finally {
            f.delete();
        }
        p.update(100);
        return dest;
    }

    /** An ISO 9660 image whose primary volume descriptor says "PSP GAME". */
    private static boolean isPspGame(File f) {
        try (RandomAccessFile raf = new RandomAccessFile(f, "r")) {
            if (raf.length() < 0x8100) return false;
            byte[] pvd = new byte[40];
            raf.seek(0x8000);
            raf.readFully(pvd);
            String magic = new String(pvd, 1, 5, "US-ASCII");
            String system = new String(pvd, 8, 32, "US-ASCII").trim();
            return pvd[0] == 1 && magic.equals("CD001") && system.startsWith("PSP GAME");
        } catch (IOException e) {
            return false;
        }
    }

    /** The image the game installs from, or null. */
    static File installedImage(File dir) {
        if (dir == null) return null;
        File[] files = dir.listFiles();
        if (files == null) return null;
        for (File f : files) {
            if (f.isFile() && f.getName().toLowerCase(Locale.ROOT).endsWith(".iso") && f.length() > 0) return f;
        }
        return null;
    }
}
