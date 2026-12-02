package com.boucydesigns.daytona;

import android.os.Build;
import android.os.Bundle;
import android.view.KeyEvent;
import android.window.OnBackInvokedDispatcher;

import org.libsdl.app.SDLActivity;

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
}
