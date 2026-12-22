package pl.herbaciarz.lomaxplus;

import android.os.Environment;
import java.io.File;
import org.libsdl.app.SDLActivity;

/* Lomax Plus - aktywnosc SDL2; caly port jest w bibliotece natywnej "main".
 * Folder gry przekazujemy jako argv[1]: Games/Lomax w pamieci telefonu (z dostepem do plikow)
 * albo folder aplikacji, gdy dostepu nie ma. */
public class LomaxActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected String[] getArguments() {
        File dir;
        if (StartActivity.hasAccess(this)) {
            dir = new File(Environment.getExternalStorageDirectory(), "Games/Lomax");
        } else {
            File ext = getExternalFilesDir(null);
            dir = new File(ext != null ? ext : getFilesDir(), "lomaxplus");
        }
        dir.mkdirs();
        return new String[] { dir.getAbsolutePath() };
    }
}
