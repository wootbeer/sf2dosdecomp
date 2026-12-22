package com.wootbeer.sf2dosdecomp;

import org.libsdl.app.SDLActivity;

/** The game: SDL runs port/main.c */
public class GameActivity extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[] { "SDL2", "main" }; }

    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) System.exit(0);      // the game starts from a clean memory next time
    }
}
