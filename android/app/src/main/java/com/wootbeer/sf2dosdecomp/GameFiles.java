package com.wootbeer.sf2dosdecomp;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.regex.Pattern;

/** The game's files, and the player's own music, pictures and MT-32 ROMs, copied into the app's own folder */
final class GameFiles {
    static final List<String> NEEDED = Arrays.asList("SF2.EXE", "INDEX.SF2", "SPRITE1.SF2", "SPRITE2.SF2", "GENERAL.SF2", "BACKDROP.SF2");
    static final List<String> USEFUL = Arrays.asList("EXTRAS.SF2", "SBDRIVER.DRV", "CONFIG.SF2", "HIGHSCOR.SF2");
    private static final String EXE_SHA1 = "b9e0deaa13a8053836fa048dab012e78c0b0d00f";
    private static final long MOST = 16 << 20;  // the largest has 1.4 MB

    /** the names in port/tracks.c and port/pictures.c */
    private static final Pattern MUSIC = Pattern.compile("(ryu|ehonda|blanka|guile|ken|chunli|zangief|dhalsim|balrog|vega|sagat|bison"
        + "|bonus|fight[12]?|title|ending|music[12])\\.(ogg|mp3|wav)"), PICTURE = Pattern.compile("(spr|pal|stage)\\w{1,16}\\.png"),
        ROM = Pattern.compile("[\\w .()-]{1,60}\\.rom");
    private static final long OWN_MOST = 256 << 20;

    final File app, folder, coming;
    int own;                                    // how many files of the player's were copied

    GameFiles(File app) { this.app = app; folder = new File(app, "gamefiles"); coming = new File(app, "gamefiles.new"); }

    boolean there() { return missing(folder) == null; }

    /** where a file of the player's own goes, or null */
    static String own(String name) {
        final String n = name.substring(Math.max(name.lastIndexOf('/'), name.lastIndexOf('\\')) + 1).toLowerCase(Locale.ROOT);
        return MUSIC.matcher(n).matches() ? "music/" + n : PICTURE.matcher(n).matches() ? "pictures/" + n
            : ROM.matcher(n).matches() ? "mt32/" + n : null;
    }

    void addOwn(String own, InputStream in) throws IOException {
        final File to = new File(app, own), part = new File(app, "own.new");
        if (!to.getParentFile().isDirectory() && !to.getParentFile().mkdirs()) throw new IOException(own);
        copy(own, in, part, OWN_MOST);
        // the same song in another format would come before it
        if (own.startsWith("music/")) for (String e : new String[] { "ogg", "mp3", "wav" }) new File(app, own.substring(0, own.length() - 3) + e).delete();
        if (!part.renameTo(to)) throw new IOException(own);
        this.own++;
    }

    void removeOwn() { empty(new File(app, "music")); empty(new File(app, "pictures")); empty(new File(app, "mt32")); }

    static String known(String name) {
        final String n = name.substring(Math.max(name.lastIndexOf('/'), name.lastIndexOf('\\')) + 1).toUpperCase(Locale.ROOT);
        return NEEDED.contains(n) || USEFUL.contains(n) ? n : null;
    }

    private static String missing(File in) {
        final StringBuilder s = new StringBuilder();
        for (String n : NEEDED) if (!new File(in, n).isFile()) s.append(s.length() == 0 ? "" : ", ").append(n);
        return s.length() == 0 ? null : s.toString();
    }

    private static void empty(File d) {
        final File[] all = d.listFiles();
        if (all != null) for (File f : all) f.delete();
        d.delete();
    }

    void begin() throws IOException {
        empty(coming);
        if (!coming.mkdirs()) throw new IOException(coming.getPath());
    }

    void add(String known, InputStream in) throws IOException { copy(known, in, new File(coming, known), MOST); }

    private static void copy(String known, InputStream in, File to, long most) throws IOException {
        try (OutputStream out = new FileOutputStream(to)) {
            final byte[] b = new byte[1 << 16];
            long total = 0;
            for (int n; (n = in.read(b)) > 0; ) {
                total += n;
                if (total > most) throw new IOException(known);
                out.write(b, 0, n);
            }
        }
    }

    /** What is missing, "" if SF2.EXE is another version, or null when the files are in place */
    String end() throws Exception {
        final String missing = missing(coming);
        if (missing != null) return missing;
        final MessageDigest md = MessageDigest.getInstance("SHA-1");
        try (InputStream in = new FileInputStream(new File(coming, "SF2.EXE"))) {
            final byte[] b = new byte[1 << 16];
            for (int n; (n = in.read(b)) > 0; ) md.update(b, 0, n);
        }
        final StringBuilder hex = new StringBuilder();
        for (byte x : md.digest()) hex.append(String.format("%02x", x));
        if (!hex.toString().equals(EXE_SHA1)) return "";
        empty(folder);
        if (!coming.renameTo(folder)) throw new IOException(folder.getPath());
        return null;
    }
}
