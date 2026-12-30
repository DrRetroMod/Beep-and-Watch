package app.beepwatch;

import android.app.Activity;
import android.app.ActivityOptions;
import android.content.ClipData;
import android.content.Intent;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;

/**
 * The way in, for the icon and for other apps (docs/LAUNCHING.md). Its name is a promise: never rename it.
 * It shows nothing and hands on to GameActivity, which has a task of its own. So flags like --activity-clear-task
 * only reach this one, and never end a game that is running.
 */
public class GwActivity extends Activity {
    static final String GAME = "app.beepwatch.GAME";
    private static final int LONGEST = 4096;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        Intent in = getIntent(), to = new Intent(this, GameActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        String game = in == null ? null : wanted(in);
        if (in != null && timing(in)) to.putExtra("timing", true);
        boolean grant = false;
        if (game != null) {
            to.putExtra(GAME, game);
            Uri u = in.getData() != null ? in.getData() : Uri.parse(game);
            if ("content".equals(u.getScheme())) { // hand on the permission to read it, if there was one
                to.setClipData(ClipData.newRawUri("", u));
                grant = (in.getFlags() & Intent.FLAG_GRANT_READ_URI_PERMISSION) != 0;
            }
        }
        Bundle where = game == null ? null : largest();
        // Without what the system may refuse: first the permission, then the display
        for (int way = 0; way < 4; way++) {
            if (((way & 1) != 0 && !grant) || ((way & 2) != 0 && where == null)) continue;
            to.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | (grant && (way & 1) == 0 ? Intent.FLAG_GRANT_READ_URI_PERMISSION : 0));
            try { startActivity(to, (way & 2) == 0 ? where : null); break; }
            catch (RuntimeException e) { Log.w("BeepWatch", "start refused", e); }
        }
        finish();
    }

    /** The address, link or path another app sent, as text. Nothing else of what it sent is looked at. */
    private static String wanted(Intent in) {
        String s = null;
        try {
            if (in.getData() != null) s = in.getData().toString();
            if (s == null) s = in.getStringExtra("rom");
            if (s == null) s = in.getStringExtra("ROM");
        } catch (RuntimeException e) { Log.w("BeepWatch", "unreadable request", e); } // extras can hold anything
        return s == null || s.isEmpty() ? null : s.length() > LONGEST ? s.substring(0, LONGEST) : s;
    }

    /** For tests; GameActivity listens to it only in debug builds. */
    private static boolean timing(Intent in) {
        try { return in.getBooleanExtra("timing", false); } catch (RuntimeException e) { return false; }
    }

    /** With several displays the picture belongs on the largest, wherever the other app is. */
    private Bundle largest() {
        Display best = null;
        long most = 0;
        for (Display d : getSystemService(DisplayManager.class).getDisplays()) {
            if ((d.getFlags() & Display.FLAG_PRIVATE) != 0 || d.getState() == Display.STATE_OFF) continue;
            Point p = new Point();
            d.getRealSize(p);
            if ((long) p.x * p.y > most) { most = (long) p.x * p.y; best = d; }
        }
        return best == null ? null : ActivityOptions.makeBasic().setLaunchDisplayId(best.getDisplayId()).toBundle();
    }
}
