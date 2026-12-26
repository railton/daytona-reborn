package com.boucydesigns.daytona;

import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.window.OnBackInvokedDispatcher;

import org.libsdl.app.SDLActivity;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;

public final class MainActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        // SDL's Java bootstrap first, then the CMake target whose OUTPUT_NAME is "main".
        return new String[] { "SDL3", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // Android's back (the gesture or the key) to the game, as SDL's AC_BACK key, which the game reads as Esc
        // (main.cpp): it closes Settings and the online screens, cancels a start, pauses a race. From Android 16
        // (target SDK 36) the system no longer sends KEYCODE_BACK nor calls onBackPressed (predictive back): without
        // this callback the back sent the app away.
        if (Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, () -> {
                if (SDLActivity.mBrokenLibraries) return;
                SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_BACK);
                SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_BACK);
            });
        }
    }

    // One HTTPS GET for the game (src/app/web_fetch.cpp, from its own thread): the answer, or null when there is
    // none, it is not 200, or it is longer than max. Nothing about the player is sent.
    public static byte[] fetch(String address, int max) {
        if (!address.startsWith("https://")) return null;
        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(address).openConnection();
            connection.setConnectTimeout(10000);
            connection.setReadTimeout(10000);
            connection.setInstanceFollowRedirects(false);
            connection.setRequestProperty("User-Agent", "daytona-reborn");
            if (connection.getResponseCode() != 200) return null;
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            try (InputStream in = connection.getInputStream()) {
                byte[] part = new byte[8192];
                for (int n; (n = in.read(part)) > 0; ) {
                    if (out.size() + n > max) return null;
                    out.write(part, 0, n);
                }
            }
            return out.toByteArray();
        } catch (Exception e) {
            Log.i("daytona", "fetch: " + e);
            return null;
        } finally {
            if (connection != null) connection.disconnect();
        }
    }
}
