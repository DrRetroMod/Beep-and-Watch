package app.beepwatch;

import android.provider.OpenableColumns;
import android.content.ClipData;
import android.app.Activity;
import android.app.Presentation;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.hardware.display.DisplayManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.util.Log;
import android.view.Display;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import java.util.ArrayList;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLControllerManager;

/** SDL draws on the display the app was opened on; the other one, if any, gets a Presentation. */
public class GameActivity extends SDLActivity implements DisplayManager.DisplayListener {
    private static final String TAG = "BeepWatch";
    private static final int PICK_FOLDER = 4201, PICK_ART = 4202, PICK_ART_FOLDER = 4203;
    private static GameActivity self;
    private DisplayManager displays;
    private Second second;
    private boolean started;

    static native void nativeInit();
    static native void nativeSecond(Surface surface, float density, int colour);
    static native void nativeSizes(int w0, int h0, float x0, float y0, float s0, int w1, int h1, float x1, float y1, float s1, String model);
    static native void nativeGone();
    static native void nativeTouch(int phase, int id, float x, float y);
    static native boolean nativeProgress(long got);
    static native void nativeInstallFailed(String why);
    static native void nativeFolder(String uri);
    static native void nativeArt(String[] namesAndUris);
    static native void nativeGame(String what);
    static native void nativeCuts(int[] boxes, int corner);

    @Override
    protected void onCreate(Bundle state) {
        final String mode = savedMode();
        use = !savedOtherApps();
        systemMode(this, mode);
        colour = colourFor(mode);
        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(colour));
        super.onCreate(state);
        if (mBrokenLibraries) return;
        mSurface.setBackgroundColor(colour); // over the surface, which is black until the first picture: see shown()
        self = this;
        nativeInit();
        game(getIntent());
        mSurface.setDefaultFocusHighlightEnabled(false); // Android would lay a light veil over the whole picture once keys are used
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        cuts();
        displays = getSystemService(DisplayManager.class);
        displays.registerDisplayListener(this, null);
    }

    @Override
    protected void onNewIntent(Intent i) { super.onNewIntent(i); setIntent(i); game(i); }

    /** A game another app asked for, see GwActivity. One that is opened again from the list of recent apps is old news. */
    private static void game(Intent i) {
        String what = i == null || (i.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) != 0 ? null : i.getStringExtra(GwActivity.GAME);
        if (what != null && !mBrokenLibraries) nativeGame(what);
    }

    /** The controller that is part of this handheld, as "vendor:product", or "": it may pass for another make. It was there first. */
    static String builtInPad() {
        if (!(android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL + " " + android.os.Build.DEVICE).toLowerCase(java.util.Locale.ROOT).contains("thor")) return "";
        android.view.InputDevice first = null;
        for (int id : android.view.InputDevice.getDeviceIds()) {
            final android.view.InputDevice d = android.view.InputDevice.getDevice(id);
            if (d == null || d.isVirtual() || (d.getSources() & android.view.InputDevice.SOURCE_GAMEPAD) != android.view.InputDevice.SOURCE_GAMEPAD) continue;
            if (first == null || d.getId() < first.getId()) first = d;
        }
        return first == null ? "" : first.getVendorId() + ":" + first.getProductId();
    }

    /** Where the camera is in the window, and how round its corners are. */
    private void cuts() {
        if (android.os.Build.VERSION.SDK_INT < 28) return;
        getWindow().getDecorView().setOnApplyWindowInsetsListener((v, insets) -> {
            final android.view.DisplayCutout cut = insets.getDisplayCutout();
            final java.util.List<android.graphics.Rect> all = cut == null ? java.util.Collections.emptyList() : cut.getBoundingRects();
            final int[] boxes = new int[all.size() * 4];
            for (int i = 0; i < all.size(); i++) {
                final android.graphics.Rect r = all.get(i);
                boxes[i * 4] = r.left; boxes[i * 4 + 1] = r.top; boxes[i * 4 + 2] = r.width(); boxes[i * 4 + 3] = r.height();
            }
            int corner = 0;
            if (android.os.Build.VERSION.SDK_INT >= 31) {
                for (int where : new int[]{android.view.RoundedCorner.POSITION_TOP_LEFT, android.view.RoundedCorner.POSITION_BOTTOM_LEFT}) {
                    final android.view.RoundedCorner c = insets.getRoundedCorner(where);
                    if (c != null) corner = Math.max(corner, c.getRadius());
                }
            }
            nativeCuts(boxes, corner);
            return v.onApplyWindowInsets(insets);
        });
    }

    // --- the colour of the start: that of the app's own light or dark mode ---

    private int colour; // until the first picture

    /** Light, dark or system, from the app's settings. */
    private String savedMode() {
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(new java.io.File(getFilesDir(), "settings.txt")))) {
            for (String l; (l = r.readLine()) != null;) if (l.startsWith("theme ")) return l.substring(6).trim();
        } catch (java.io.IOException e) { /* the first start */ }
        return "system";
    }

    /** Whether the other display is left to other apps in all games: then nothing of ours appears there at the start. */
    private boolean savedOtherApps() {
        int n = 0;
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(new java.io.File(getFilesDir(), "settings.txt")))) {
            for (String l; (l = r.readLine()) != null;) {
                if (l.equals("onescreen 1")) return true;
                final String[] p = l.split(" ");
                if (p.length > 4 && p[0].equals("layout") && (p[1].equals("*/0") || p[1].equals("*/1")) && p[4].equals("4")) n++;
            }
        } catch (java.io.IOException e) { /* the first start */ }
        return n == 2;
    }

    private int colourFor(String mode) {
        if (!mode.equals("light") && !mode.equals("dark")) return getColor(R.color.back);
        android.content.res.Configuration c = new android.content.res.Configuration(getResources().getConfiguration());
        c.uiMode = c.uiMode & ~android.content.res.Configuration.UI_MODE_NIGHT_MASK
                | (mode.equals("dark") ? android.content.res.Configuration.UI_MODE_NIGHT_YES : android.content.res.Configuration.UI_MODE_NIGHT_NO);
        return createConfigurationContext(c).getColor(R.color.back);
    }

    /** From Android 12 on the system's own start picture follows this too, from the next start. */
    private static void systemMode(android.content.Context c, String mode) {
        if (android.os.Build.VERSION.SDK_INT < 31) return;
        c.getSystemService(android.app.UiModeManager.class).setApplicationNightMode(mode.equals("light") ? android.app.UiModeManager.MODE_NIGHT_NO
                : mode.equals("dark") ? android.app.UiModeManager.MODE_NIGHT_YES : android.app.UiModeManager.MODE_NIGHT_AUTO);
    }

    static void mode(String mode) {
        final GameActivity a = self;
        if (a != null) a.runOnUiThread(() -> systemMode(a, mode));
    }

    /** What lies over a surface goes when its first picture has reached the display. */
    private static void uncover(View v) { v.postOnAnimation(() -> v.postOnAnimation(() -> v.setBackground(null))); }

    static void shown() {
        final GameActivity a = self;
        if (a != null) a.runOnUiThread(() -> uncover(mSurface));
    }

    /** Back to the app that started the game. */
    static void leave() {
        final GameActivity a = self;
        if (a != null) a.runOnUiThread(() -> a.moveTaskToBack(true));
    }

    /** What the owner of an address calls the file, or "". */
    static String nameOf(String uri) {
        final GameActivity a = self;
        return a == null ? "" : a.displayName(Uri.parse(uri));
    }

    /**
     * Back is for the app's menu. SDL would take the Back of a device with buttons of its own for the Select of a controller, which is Game B.
     * It gets one press and one release, however long it is held.
     */
    private static boolean back(KeyEvent e) {
        if (e.getKeyCode() != KeyEvent.KEYCODE_BACK || mBrokenLibraries) return false;
        if (e.getAction() == KeyEvent.ACTION_DOWN && e.getRepeatCount() == 0) onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        else if (e.getAction() == KeyEvent.ACTION_UP) onNativeKeyUp(KeyEvent.KEYCODE_BACK);
        return true;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) { return back(e) || super.dispatchKeyEvent(e); }

    /** Debug builds only: `am start ... --ez timing true` logs the state of the sound. */
    @Override
    protected String[] getArguments() {
        boolean debug = (getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        return debug && getIntent() != null && getIntent().getBooleanExtra("timing", false) ? new String[] {"--timing"} : new String[0];
    }

    @Override
    protected void onStart() { super.onStart(); started = true; updateSecond(); }

    @Override
    protected void onStop() { started = false; updateSecond(); super.onStop(); }

    @Override
    protected void onDestroy() {
        if (displays != null) displays.unregisterDisplayListener(this);
        if (self == this) self = null;
        boolean over = isFinishing();
        super.onDestroy(); // waits until the game is saved
        if (over) System.exit(0); // SDL cannot start a second time in the same process
    }

    @Override public void onDisplayAdded(int id) { updateSecond(); }
    @Override public void onDisplayRemoved(int id) { updateSecond(); }
    @Override public void onDisplayChanged(int id) { updateSecond(); }

    private boolean use = true; // otherwise the system has the other display, and shows its home screen or another app there
    private boolean known; // the app has been told of that display

    static void useSecond(boolean on) {
        final GameActivity a = self;
        if (a != null) a.runOnUiThread(() -> { a.use = on; a.updateSecond(); });
    }

    private void updateSecond() {
        if (displays == null) return;
        Display want = null;
        if (started) {
            // Never assume an id: devices differ on which panel is the main one.
            int own = getWindowManager().getDefaultDisplay().getDisplayId();
            for (Display d : displays.getDisplays()) {
                if (d.getDisplayId() == own || (d.getFlags() & Display.FLAG_PRIVATE) != 0 || d.getState() == Display.STATE_OFF) continue;
                want = d;
                break;
            }
        }
        if (want != null) { sizes(want); known = true; } else if (known && started) { nativeGone(); known = false; }
        if (!use) want = null;
        if (second != null && (want == null || second.getDisplay().getDisplayId() != want.getDisplayId() || !second.isShowing())) {
            second.dismiss();
            second = null;
        }
        if (want != null && second == null) {
            try {
                second = new Second(want);
                second.show();
            } catch (WindowManager.InvalidDisplayException e) {
                Log.w(TAG, "second display went away", e);
                second = null;
            }
        }
    }

    /** Both displays in full, as they report themselves. */
    private void sizes(Display other) {
        android.util.DisplayMetrics a = new android.util.DisplayMetrics(), b = new android.util.DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(a);
        other.getRealMetrics(b);
        nativeSizes(a.widthPixels, a.heightPixels, a.xdpi, a.ydpi, a.density, b.widthPixels, b.heightPixels, b.xdpi, b.ydpi, b.density,
                android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL + " " + android.os.Build.DEVICE);
    }

    private class Second extends Presentation implements SurfaceHolder.Callback {
        private SurfaceView view;

        Second(Display d) { super(GameActivity.this, d); }

        @Override
        protected void onCreate(Bundle state) {
            super.onCreate(state);
            setCancelable(false);
            view = new SurfaceView(getContext());
            view.setDefaultFocusHighlightEnabled(false);
            view.getHolder().setFormat(android.graphics.PixelFormat.RGBA_8888);
            view.getHolder().addCallback(this);
            view.setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
            // Plain from its very first moment, in the colour of the start screen
            getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(colour));
            view.setBackgroundColor(colour);
            getWindow().setWindowAnimations(0);
            setContentView(view);
        }

        @Override public void surfaceCreated(SurfaceHolder h) { }
        @Override public void surfaceChanged(SurfaceHolder h, int format, int w, int hgt) { nativeSecond(h.getSurface(), getResources().getDisplayMetrics().density, colour); uncover(view); } // it is in that colour now
        @Override public void surfaceDestroyed(SurfaceHolder h) { nativeSecond(null, 1, 0); }

        @Override
        public boolean dispatchTouchEvent(MotionEvent e) {
            int a = e.getActionMasked(), i = e.getActionIndex();
            switch (a) {
                case MotionEvent.ACTION_DOWN: case MotionEvent.ACTION_POINTER_DOWN:
                    nativeTouch(0, e.getPointerId(i), e.getX(i), e.getY(i)); break;
                case MotionEvent.ACTION_MOVE:
                    for (int p = 0; p < e.getPointerCount(); p++) nativeTouch(1, e.getPointerId(p), e.getX(p), e.getY(p));
                    break;
                case MotionEvent.ACTION_UP: case MotionEvent.ACTION_POINTER_UP:
                    nativeTouch(2, e.getPointerId(i), e.getX(i), e.getY(i)); break;
                case MotionEvent.ACTION_CANCEL:
                    for (int p = 0; p < e.getPointerCount(); p++) nativeTouch(2, e.getPointerId(p), -1, -1);
                    break;
            }
            return true;
        }

        // A touch here moves key focus to this display, so pass the buttons and sticks on to SDL.
        @Override
        public boolean dispatchKeyEvent(KeyEvent e) {
            if (back(e)) return true;
            int k = e.getKeyCode();
            if (k == KeyEvent.KEYCODE_VOLUME_UP || k == KeyEvent.KEYCODE_VOLUME_DOWN || k == KeyEvent.KEYCODE_VOLUME_MUTE) return super.dispatchKeyEvent(e);
            return SDLActivity.handleKeyEvent(view, k, e, null) || super.dispatchKeyEvent(e);
        }

        @Override
        public boolean dispatchGenericMotionEvent(MotionEvent e) {
            if (SDLControllerManager.isDeviceSDLJoystick(e.getDeviceId())) return SDLControllerManager.handleJoystickMotionEvent(e);
            return super.dispatchGenericMotionEvent(e);
        }
    }

    // --- new versions ---

    /** One GET into a file. Returns the status, 0 when it failed, -2 when it was stopped. */
    static int fetch(String address, String file, long limit) {
        java.net.HttpURLConnection c = null;
        try {
            java.net.URL u = new java.net.URL(address);
            for (int hop = 0; hop < 6; hop++) {
                if (!"https".equals(u.getProtocol())) return 0;
                c = (java.net.HttpURLConnection) u.openConnection();
                c.setInstanceFollowRedirects(false); // so that every step is checked
                c.setConnectTimeout(10000);
                c.setReadTimeout(15000);
                c.setUseCaches(false);
                c.setRequestProperty("User-Agent", "BeepWatch"); // the usual one names the device
                c.setRequestProperty("Accept-Encoding", "identity");
                int status = c.getResponseCode();
                String to = c.getHeaderField("Location");
                if (status >= 300 && status < 400 && to != null) { c.disconnect(); u = new java.net.URL(u, to); continue; }
                if (status != 200) return status;
                long got = 0;
                try (java.io.InputStream in = c.getInputStream(); java.io.OutputStream out = new java.io.FileOutputStream(file)) {
                    byte[] part = new byte[1 << 16];
                    for (int n; (n = in.read(part)) > 0; ) {
                        got += n;
                        if (got > limit) return 0;
                        out.write(part, 0, n);
                        if (!nativeProgress(got)) return -2;
                    }
                }
                long said = c.getContentLengthLong();
                return said >= 0 && said != got ? 0 : 200;
            }
        } catch (java.io.IOException e) {
            Log.i(TAG, "no answer: " + e);
        } finally { if (c != null) c.disconnect(); }
        return 0;
    }

    /** Hands a checked APK to Android's installer, which asks the user before anything happens. */
    static void install(String file) {
        final GameActivity a = self;
        if (a == null) return;
        new Thread(() -> {
            java.io.File apk = new java.io.File(file);
            try {
                android.content.pm.PackageInstaller all = a.getPackageManager().getPackageInstaller();
                android.content.pm.PackageInstaller.SessionParams p = new android.content.pm.PackageInstaller.SessionParams(android.content.pm.PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                p.setAppPackageName(a.getPackageName()); // it can only replace this app
                p.setSize(apk.length());
                int id = all.createSession(p);
                try (android.content.pm.PackageInstaller.Session s = all.openSession(id)) {
                    try (java.io.InputStream in = new java.io.FileInputStream(apk); java.io.OutputStream out = s.openWrite("app", 0, apk.length())) {
                        byte[] part = new byte[1 << 16];
                        for (int n; (n = in.read(part)) > 0; ) out.write(part, 0, n);
                        s.fsync(out);
                    }
                    Intent back = new Intent(a, InstallResult.class);
                    int flags = android.app.PendingIntent.FLAG_UPDATE_CURRENT | (android.os.Build.VERSION.SDK_INT >= 31 ? android.app.PendingIntent.FLAG_MUTABLE : 0); // the system adds its answer
                    s.commit(android.app.PendingIntent.getBroadcast(a, id, back, flags).getIntentSender());
                }
            } catch (Exception e) {
                Log.w(TAG, "cannot install", e);
                nativeInstallFailed("Android could not open the downloaded file.");
            } finally { apk.delete(); }
        }).start();
    }

    /** The installer's answers. Not open to other apps (see the manifest), as it opens what it is given. */
    public static class InstallResult extends android.content.BroadcastReceiver {
        @Override public void onReceive(android.content.Context c, Intent i) { installResult(i); }
    }

    private static void installResult(Intent i) {
        final GameActivity a = self;
        if (a == null) return;
        int status = i.getIntExtra(android.content.pm.PackageInstaller.EXTRA_STATUS, android.content.pm.PackageInstaller.STATUS_FAILURE);
        if (status == android.content.pm.PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent ask = i.getParcelableExtra(Intent.EXTRA_INTENT);
            try { if (ask != null) a.startActivity(ask); } catch (Exception e) { nativeInstallFailed("Android's installer could not be opened."); }
        } else if (status != android.content.pm.PackageInstaller.STATUS_SUCCESS && status != android.content.pm.PackageInstaller.STATUS_FAILURE_ABORTED) {
            String why = i.getStringExtra(android.content.pm.PackageInstaller.EXTRA_STATUS_MESSAGE);
            nativeInstallFailed(status == android.content.pm.PackageInstaller.STATUS_FAILURE_CONFLICT ? "It is signed differently from the version you have. Install it from its page after removing this one."
                    : why == null ? "Android refused it." : why);
        }
    }

    // --- choosing and reading the user's folder ---

    static void pickFolder(boolean artwork) {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        pick(i, artwork ? PICK_ART_FOLDER : PICK_FOLDER);
    }

    static void pickArt() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*"); // providers disagree on the type of a .zip
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        pick(i, PICK_ART);
    }

    private static void pick(Intent i, int request) {
        final GameActivity a = self;
        if (a == null) return;
        a.runOnUiThread(() -> { try { a.startActivityForResult(i, request); } catch (Exception e) { Log.e(TAG, "no file picker", e); } });
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (request != PICK_FOLDER && request != PICK_ART && request != PICK_ART_FOLDER) { super.onActivityResult(request, result, data); return; }
        if (result != Activity.RESULT_OK || data == null) return;
        if (request == PICK_ART) {
            ArrayList<Uri> uris = new ArrayList<>();
            ClipData many = data.getClipData();
            if (many != null) for (int n = 0; n < many.getItemCount(); n++) uris.add(many.getItemAt(n).getUri());
            else if (data.getData() != null) uris.add(data.getData());
            String[] out = new String[uris.size() * 2];
            for (int n = 0; n < uris.size(); n++) { out[n * 2] = displayName(uris.get(n)); out[n * 2 + 1] = uris.get(n).toString(); }
            nativeArt(out);
            return;
        }
        Uri tree = data.getData();
        if (tree == null) return;
        try { getContentResolver().takePersistableUriPermission(tree, Intent.FLAG_GRANT_READ_URI_PERMISSION); }
        catch (SecurityException e) { Log.w(TAG, "folder access will not outlast this run", e); }
        if (request == PICK_FOLDER) nativeFolder(tree.toString());
        else nativeArt(new String[] {displayName(DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree))), "tree:" + tree});
    }

    private String displayName(Uri u) {
        try (Cursor c = getContentResolver().query(u, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && c.getString(0) != null) return c.getString(0);
        } catch (Exception e) { Log.w(TAG, "no name for " + u, e); }
        String last = u.getLastPathSegment();
        return last == null ? "file" : last;
    }

    /** Every file below the folder: path below it, URI, URI of the folder it is in, and so on. */
    static String[] listFiles(String tree) {
        ArrayList<String> out = new ArrayList<>();
        GameActivity a = self;
        if (a != null) {
            Uri t = Uri.parse(tree);
            // a folder further down is named as a document inside the tree the user allowed
            try { walk(a.getContentResolver(), t, DocumentsContract.isDocumentUri(a, t) ? DocumentsContract.getDocumentId(t) : DocumentsContract.getTreeDocumentId(t), "", 0, out); }
            catch (Exception e) { Log.w(TAG, "cannot read " + tree, e); }
        }
        return out.toArray(new String[0]);
    }

    private static void walk(ContentResolver r, Uri tree, String doc, String path, int depth, ArrayList<String> out) {
        ArrayList<String[]> folders = new ArrayList<>();
        String[] cols = {DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE};
        String here = DocumentsContract.buildDocumentUriUsingTree(tree, doc).toString();
        try (Cursor c = r.query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, doc), cols, null, null, null)) {
            while (c != null && c.moveToNext() && out.size() < 60000) {
                String id = c.getString(0), name = c.getString(1);
                if (name == null) continue;
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(c.getString(2))) { folders.add(new String[] {id, path + name + "/"}); continue; }
                out.add(path + name);
                out.add(DocumentsContract.buildDocumentUriUsingTree(tree, id).toString());
                out.add(here);
            }
        }
        if (depth < 5) for (String[] f : folders) walk(r, tree, f[0], f[1], depth + 1, out);
    }

    static int openUri(String uri) {
        GameActivity a = self;
        if (a == null) return -1;
        try (ParcelFileDescriptor p = a.getContentResolver().openFileDescriptor(Uri.parse(uri), "r")) {
            return p == null ? -1 : p.detachFd();
        } catch (Exception e) {
            Log.w(TAG, "cannot open " + uri, e);
            return -1;
        }
    }
}
