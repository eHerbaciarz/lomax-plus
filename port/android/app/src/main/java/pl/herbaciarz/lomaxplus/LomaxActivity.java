package pl.herbaciarz.lomaxplus;

import org.libsdl.app.SDLActivity;

/* Lomax Plus - aktywnosc SDL2; caly port jest w bibliotece natywnej "main" */
public class LomaxActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
