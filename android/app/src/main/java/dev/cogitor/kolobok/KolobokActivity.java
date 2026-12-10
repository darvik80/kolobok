package dev.cogitor.kolobok;

import android.os.Build;
import android.os.Bundle;
import android.view.KeyEvent;
import android.window.OnBackInvokedDispatcher;

import org.libsdl.app.SDLActivity;

public class KolobokActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU && !mBrokenLibraries) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                OnBackInvokedDispatcher.PRIORITY_DEFAULT,
                () -> {
                    onNativeKeyDown(KeyEvent.KEYCODE_BACK);
                    onNativeKeyUp(KeyEvent.KEYCODE_BACK);
                }
            );
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[]{
            "SDL3",
            "SDL3_image",
            "SDL3_mixer",
            "main"
        };
    }

    // adb shell am start -n dev.cogitor.kolobok/.KolobokActivity --es args "--debug --quest kasha"
    @Override
    protected String[] getArguments() {
        String args = getIntent().getStringExtra("args");
        return BuildConfig.DEBUG && args != null ? args.trim().split("\\s+") : new String[0];
    }
}
