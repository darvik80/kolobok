package dev.cogitor.kolobok;

import org.libsdl.app.SDLActivity;

public class KolobokActivity extends SDLActivity {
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
