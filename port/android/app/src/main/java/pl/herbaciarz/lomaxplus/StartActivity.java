package pl.herbaciarz.lomaxplus;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;

/* Ekran startowy: gra lezy w publicznym folderze Games/Lomax, wiec najpierw prosimy o dostep do plikow.
 * Android 11+: "Dostep do wszystkich plikow" (ustawienia systemu), Android 6-10: zwykle uprawnienie do pamieci.
 * Gdy uzytkownik odmowi, gra startuje z folderu aplikacji (Android/data/.../files/lomaxplus). */
public class StartActivity extends Activity {
    private static final int REQ = 1;
    private boolean asked;

    static boolean hasAccess(Activity a) {
        if (Build.VERSION.SDK_INT >= 30) return Environment.isExternalStorageManager();
        if (Build.VERSION.SDK_INT >= 23)
            return a.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
        return true;
    }

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        if (hasAccess(this)) { launch(); return; }
        asked = true;
        if (Build.VERSION.SDK_INT >= 30) {
            try {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                        Uri.parse("package:" + getPackageName())), REQ);
            } catch (Exception e) {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION), REQ);
            }
        } else {
            requestPermissions(new String[] { Manifest.permission.READ_EXTERNAL_STORAGE,
                    Manifest.permission.WRITE_EXTERNAL_STORAGE }, REQ);
        }
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) { launch(); }

    @Override
    public void onRequestPermissionsResult(int req, String[] p, int[] r) { launch(); }

    private void launch() {
        startActivity(new Intent(this, LomaxActivity.class));
        finish();
    }
}
