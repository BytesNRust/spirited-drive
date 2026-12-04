package com.bytesnrust.spiriteddrive.android;

import org.libsdl.app.SDLActivity;
import android.content.pm.PackageManager;
import android.os.Bundle;
import java.io.File;
import java.io.ByteArrayOutputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;

/** SDL host; engine assets and the player's files occupy separate directories. */
public final class GameActivity extends SDLActivity {
    private boolean classic;

    private void copyAssets(String source, File target) throws IOException {
        String[] entries = getAssets().list(source);
        if (entries != null && entries.length > 0) {
            if (!target.isDirectory() && !target.mkdirs()) throw new IOException("Cannot create " + target);
            for (String name : entries) copyAssets(source + "/" + name, new File(target, name));
        } else {
            try (InputStream in = getAssets().open(source); OutputStream out = new FileOutputStream(target)) {
                byte[] buffer = new byte[65536];
                int count;
                while ((count = in.read(buffer)) != -1) out.write(buffer, 0, count);
            }
        }
    }

    private static void deleteTree(File file) throws IOException {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) deleteTree(child);
        if (file.exists() && !file.delete()) throw new IOException("Cannot replace engine asset " + file);
    }

    private static void seed(File dir, String name, String text) throws IOException {
        File file = new File(dir, name);
        if (!file.exists()) Files.write(file.toPath(), text.getBytes(StandardCharsets.UTF_8));
    }

    private void prepareFiles() throws IOException, PackageManager.NameNotFoundException {
        Bundle metadata = getPackageManager().getApplicationInfo(getPackageName(), PackageManager.GET_META_DATA).metaData;
        classic = metadata != null && metadata.getBoolean("pocket_classic_controls", false);
        File engine = new File(getFilesDir(), "engine");
        String version;
        try (InputStream in = getAssets().open("engine-version")) {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] buffer = new byte[128];
            int count;
            while ((count = in.read(buffer)) != -1) {
                bytes.write(buffer, 0, count);
                if (bytes.size() > 128) throw new IOException("Invalid engine asset version");
            }
            version = new String(bytes.toByteArray(), StandardCharsets.US_ASCII).trim();
            if (version.isEmpty()) throw new IOException("Empty engine asset version");
        }
        File marker = new File(engine, "asset-version");
        String installed = marker.isFile() ? new String(Files.readAllBytes(marker.toPath()), StandardCharsets.US_ASCII).trim() : "";
        if (!version.equals(installed)) {
            // Only regenerable engine assets are replaced; user files are never deleted.
            deleteTree(engine);
            copyAssets("engine", engine);
            Files.write(marker.toPath(), version.getBytes(StandardCharsets.US_ASCII));
        }
        File user = new File(getFilesDir(), "user");
        if (!user.isDirectory() && !user.mkdirs()) throw new IOException("Cannot create player folder");
        File data = new File(getFilesDir(), "gamedata");
        if (!data.isDirectory() && !data.mkdirs()) throw new IOException("Cannot create game data folder");
        seed(user, "port.cfg", classic ? "profile=restored\n" : "profile=stock\n");
        for (String profile : new String[]{"stock", "restored", "restomod"})
            seed(user, profile + ".cfg", "fullscreen=1\n" + (classic ? "format=4:3\nscale=fill\nrefresh_hz=60\nrender_scale=1\nrender_bands=2\n" : ""));
        if (classic) seed(user, "controls.cfg", "steer_left=button13\nsteer_right=button14\ngas=axis5+,button0\nbrake=axis4+,button1\ngear_up=button0,button10\ngear_down=button1,button9\ncamera=button2\nhandbrake=button3\nhorn=button4\npause=button6\nlook_back=button12\nnitro=button11\n");
    }

    @Override public void onCreate(Bundle state) {
        try {
            prepareFiles();
        } catch (IOException | PackageManager.NameNotFoundException e) {
            throw new IllegalStateException("Unable to prepare Spirited Drive files", e);
        }
        super.onCreate(state);
    }

    @Override protected String[] getLibraries() { return new String[]{"SDL3", "main"}; }

    @Override protected String[] getArguments() {
        SDLActivity.nativeSetenv("TNFS_NO_SEND", "1"); // development APK, no first-run consent dialog
        SDLActivity.nativeSetenv("TNFS_POCKET_CLASSIC", classic ? "1" : "0");
        ArrayList<String> args = new ArrayList<>(Arrays.asList("--data", new File(getFilesDir(), "gamedata").getAbsolutePath(), "--user", new File(getFilesDir(), "user").getAbsolutePath()));
        // adb development arguments follow the normal defaults (e.g. --drive TR1).
        String extra = getIntent().getStringExtra("args");
        if (extra != null && !extra.trim().isEmpty()) args.addAll(Arrays.asList(extra.trim().split("\\s+")));
        return args.toArray(new String[0]);
    }
}
