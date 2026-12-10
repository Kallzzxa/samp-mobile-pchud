package com.sampmobile.launcher.game;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import com.sampmobile.launcher.R;
import com.sampmobile.launcher.utils.GameDataImporter;

import org.json.JSONObject;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Enumeration;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/**
 * Remote maintenance gate + single-package game-data installer.
 *
 * Downloads the complete data package (files.zip hosted on MediaFire / direct URL)
 * configured in app.json. Completion is version-pinned: once data_version is
 * installed and verified, the launcher will not prompt again.
 */
public final class GameDataManager {
    private static final String APP_CONFIG = "https://raw.githubusercontent.com/Kallzzxa/hehehaha/refs/heads/main/app.json";
    private static final String FALLBACK_DATA_PAGE = "https://www.mediafire.com/file/rhkel93l3frrgtn/files.zip/file";
    private static final String FALLBACK_DATA_VERSION = "1";

    private static final String PREFS = "samp_game_data";
    private static final String KEY_DATA_VERSION = "data_version";
    private static final String MARKER = "SAMP/.data_ready";

    /** Browser User-Agent for download hosts that require browser-like headers. */
    public static final String BROWSER_UA = "Mozilla/5.0 (Linux; Android 13) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36";

    private static final int ACCENT = Color.rgb(240, 180, 41);
    private static final int CARD = Color.rgb(29, 35, 52);
    private static final int WHITE = Color.rgb(245, 247, 255);
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final ExecutorService IO = Executors.newSingleThreadExecutor();

    public interface ReadyCallback { void onReady(); }

    private static final class DataInfo {
        String url;
        String version;
        long size;
        String sentinel;
    }

    private GameDataManager() {}

    public static void checkAndPrepare(Activity activity, ReadyCallback callback) {
        showLoading(activity, "Checking Launcher", "Connecting to configuration server...");
        IO.execute(() -> {
            try {
                JSONObject config = getJson(APP_CONFIG);
                boolean status = config.optBoolean("status", false)
                        && config.optBoolean("app_status", true)
                        && config.optBoolean("app_server_status", true);
                if (!status) {
                    MAIN.post(() -> showMaintenance(activity));
                    return;
                }
                DataInfo info = new DataInfo();
                info.url = config.optString("data_url", FALLBACK_DATA_PAGE);
                if (info.url.isEmpty()) info.url = FALLBACK_DATA_PAGE;
                info.version = config.optString("data_version", FALLBACK_DATA_VERSION);
                if (info.version.isEmpty()) info.version = FALLBACK_DATA_VERSION;
                info.size = config.optLong("data_size", 0);
                info.sentinel = config.optString("data_sentinel", "SAMP/SAMP.ide");

                String installed = activity.getSharedPreferences(PREFS, Activity.MODE_PRIVATE)
                        .getString(KEY_DATA_VERSION, "");
                if (info.version.equals(installed) && isInstalled(activity, info)) {
                    MAIN.post(() -> {
                        dismissLoading();
                        if (!activity.isFinishing() && callback != null) callback.onReady();
                    });
                    return;
                }
                if (hasPastedData(activity, info)) {
                    android.util.Log.i("GameDataManager",
                            "Adopted existing game data (version " + info.version + ")");
                    markInstalled(activity, info);
                    MAIN.post(() -> {
                        dismissLoading();
                        if (!activity.isFinishing() && callback != null) callback.onReady();
                    });
                    return;
                }
                final DataInfo fi = info;
                MAIN.post(() -> showDownloadOffer(activity, fi, callback));
            } catch (Exception e) {
                android.util.Log.e("GameDataManager", "Config check failed", e);
                MAIN.post(() -> showNetworkError(activity, e.getMessage(), callback));
            }
        });
    }

    /** Version-pinned completion check: marker + version + optional sentinel file. */
    private static boolean isInstalled(Activity a, DataInfo info) {
        try {
            File root = a.getExternalFilesDir(null);
            if (root == null) return false;
            File marker = new File(root, MARKER);
            if (!marker.isFile()) return false;
            if (info.sentinel != null && !info.sentinel.isEmpty()) {
                File s = new File(root, info.sentinel);
                if (!s.exists()) return false;
            }
            String[] list = root.list();
            return list != null && list.length > 0;
        } catch (Exception e) {
            return false;
        }
    }

    /**
     * Checks whether game data was already placed manually or imported earlier
     * so we can adopt it instead of forcing a redundant download.
     */
    private static boolean hasPastedData(Activity a, DataInfo info) {
        try {
            File root = a.getExternalFilesDir(null);
            if (root == null) return false;
            if (GameDataImporter.isGameDataReady(root)) return true;
            if (info.sentinel == null || info.sentinel.isEmpty()) return false;
            File s = new File(root, info.sentinel);
            if (!s.exists()) return false;
            String[] list = root.list();
            return list != null && list.length > 0;
        } catch (Exception e) {
            return false;
        }
    }

    private static void markInstalled(Context a, DataInfo info) {
        try {
            File root = a.getExternalFilesDir(null);
            if (root == null) return;
            File marker = new File(root, MARKER);
            File parent = marker.getParentFile();
            if (parent != null && !parent.exists()) parent.mkdirs();
            try (OutputStream os = new FileOutputStream(marker)) {
                os.write(info.version.getBytes("UTF-8"));
            }
            a.getSharedPreferences(PREFS, Activity.MODE_PRIVATE)
                    .edit().putString(KEY_DATA_VERSION, info.version).apply();
        } catch (Exception e) {
            android.util.Log.e("GameDataManager", "markInstalled failed", e);
        }
    }

    private static volatile AlertDialog loadingDialog;

    private static void showLoading(Activity a, String title, String message) {
        if (a.isFinishing()) return;
        dismissLoading();
        LinearLayout root = panel(a);
        root.setPadding(dp(a, 24), dp(a, 22), dp(a, 24), dp(a, 22));
        TextView h = text(a, title, 21, true);
        TextView m = text(a, message, 14, false);
        m.setTextColor(Color.LTGRAY);
        ProgressBar p = new ProgressBar(a);
        p.setIndeterminate(true);
        root.addView(h);
        addGap(a, root, 8);
        root.addView(m);
        addGap(a, root, 18);
        root.addView(p);
        AlertDialog d = new AlertDialog.Builder(a).setView(root).setCancelable(false).create();
        d.setOnShowListener(v -> styleWindow(a, d));
        loadingDialog = d;
        d.show();
        styleWindow(a, d);
    }

    private static void dismissLoading() {
        try {
            if (loadingDialog != null && loadingDialog.isShowing()) loadingDialog.dismiss();
        } catch (Exception ignored) {}
        loadingDialog = null;
    }

    private static void showMaintenance(Activity a) {
        if (a.isFinishing()) return;
        dismissLoading();
        setImmersive(a, false);
        LinearLayout root = panel(a);
        root.setPadding(dp(a, 24), dp(a, 24), dp(a, 24), dp(a, 22));
        ImageView icon = iconView(a, R.drawable.ic_gear, 56);
        TextView title = text(a, "Launcher Maintenance", 22, true);
        title.setGravity(Gravity.CENTER);
        TextView msg = text(a, "The SA-MP client is currently undergoing maintenance for an update.", 14, false);
        msg.setTextColor(Color.LTGRAY);
        msg.setGravity(Gravity.CENTER);
        Button exit = button(a, "EXIT");
        exit.setOnClickListener(v -> {
            a.finishAffinity();
            android.os.Process.killProcess(android.os.Process.myPid());
        });
        root.addView(icon);
        addGap(a, root, 8);
        root.addView(title);
        addGap(a, root, 10);
        root.addView(msg);
        addGap(a, root, 22);
        root.addView(exit);
        AlertDialog d = new AlertDialog.Builder(a).setView(root).setCancelable(false).create();
        d.show();
        styleWindow(a, d);
    }

    private static void showNetworkError(Activity a, String detail, ReadyCallback cb) {
        if (a.isFinishing()) return;
        dismissLoading();
        setImmersive(a, false);
        boolean localReady = GameDataImporter.isGameDataReady(a.getExternalFilesDir(null));
        AlertDialog.Builder b = new AlertDialog.Builder(a)
                .setTitle("Failed to Load Game Data")
                .setMessage("Unable to fetch configuration (app.json). Please check your internet connection and try again.\n\n"
                        + (detail == null ? "" : detail))
                .setCancelable(false)
                .setPositiveButton("RETRY", (d, w) -> checkAndPrepare(a, cb))
                .setNegativeButton("EXIT", (d, w) -> a.finishAffinity());
        if (localReady) {
            b.setNeutralButton("PLAY OFFLINE", (d, w) -> {
                if (cb != null && !a.isFinishing()) cb.onReady();
            });
        }
        b.show();
    }

    private static void showDownloadOffer(Activity a, DataInfo info, ReadyCallback cb) {
        if (a.isFinishing()) return;
        dismissLoading();
        setImmersive(a, true);
        LinearLayout root = panel(a);
        root.setPadding(dp(a, 22), dp(a, 22), dp(a, 22), dp(a, 20));
        ImageView icon = iconView(a, R.drawable.ic_package, 56);
        TextView title = text(a, "Download Game Data", 22, true);
        title.setGravity(Gravity.CENTER);
        String sizeTxt = info.size > 0 ? " • " + fmtBytes(info.size) : "";
        TextView sub = text(a, "Complete game data package" + sizeTxt + "\nVersion " + info.version + " — one-time download.", 14, false);
        sub.setTextColor(Color.LTGRAY);
        sub.setGravity(Gravity.CENTER);
        Button dl = button(a, "DOWNLOAD NOW");
        root.addView(icon);
        addGap(a, root, 6);
        root.addView(title);
        addGap(a, root, 8);
        root.addView(sub);
        addGap(a, root, 18);
        root.addView(dl);
        AlertDialog d = new AlertDialog.Builder(a).setView(root).setCancelable(false).create();
        d.show();
        styleWindow(a, d);
        dl.setOnClickListener(v -> {
            d.dismiss();
            startInstall(a, info, cb);
        });
    }

    private static final class ProgressUi {
        AlertDialog dialog;
        TextView phase, detail, speed;
        ProgressBar bar;
    }

    private static ProgressUi showProgress(Activity a) {
        setImmersive(a, true);
        LinearLayout root = panel(a);
        root.setPadding(dp(a, 22), dp(a, 22), dp(a, 24), dp(a, 20));
        ImageView pic = iconView(a, R.drawable.ic_download, 48);
        TextView title = text(a, "Preparing Game Data", 21, true);
        title.setGravity(Gravity.CENTER);
        TextView phase = text(a, "Connecting...", 14, false);
        phase.setTextColor(Color.LTGRAY);
        ProgressBar bar = new ProgressBar(a, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        bar.setProgress(0);
        bar.setProgressTintList(ColorStateList.valueOf(ACCENT));
        TextView detail = text(a, "", 13, false);
        detail.setTextColor(Color.LTGRAY);
        TextView speed = text(a, "", 13, false);
        speed.setTextColor(Color.LTGRAY);
        root.addView(pic);
        addGap(a, root, 6);
        root.addView(title);
        addGap(a, root, 10);
        root.addView(phase);
        addGap(a, root, 12);
        root.addView(bar);
        addGap(a, root, 8);
        root.addView(detail);
        addGap(a, root, 2);
        root.addView(speed);
        AlertDialog d = new AlertDialog.Builder(a).setView(root).setCancelable(false).create();
        d.show();
        styleWindow(a, d);
        ProgressUi ui = new ProgressUi();
        ui.dialog = d;
        ui.phase = phase;
        ui.detail = detail;
        ui.speed = speed;
        ui.bar = bar;
        return ui;
    }

    private static void startInstall(Activity a, DataInfo info, ReadyCallback cb) {
        if (a.isFinishing()) return;
        readyCallback = cb;
        registerProgressUi(a);
        GameDataDownloadService.start(a,
                GameDataDownloadService.ACTION_GAME_DATA,
                info.url, info.version, info.size, info.sentinel);
    }

    private static volatile ReadyCallback readyCallback;
    private static volatile GameDataDownloadService.Listener progressListener;

    private static void registerProgressUi(Activity a) {
        unregisterProgressUi();
        ProgressUi ui = showProgress(a);
        GameDataDownloadService.Listener l = s -> {
            if (a.isFinishing() || a.isDestroyed()) {
                unregisterProgressUi();
                return;
            }
            MAIN.post(() -> {
                try {
                    if (!ui.dialog.isShowing()) return;
                    if (s.detail != null) {
                        ui.phase.setText(phaseLabel(s.phase));
                        ui.detail.setText(s.detail);
                        ui.speed.setText("");
                    }
                    ui.bar.setProgress(s.percent * 10);
                } catch (Exception ignored) {}
                if (s.phase == GameDataDownloadService.PHASE_DONE) {
                    unregisterProgressUi();
                    try { if (ui.dialog.isShowing()) ui.dialog.dismiss(); } catch (Exception ignored) {}
                    dismissLoading();
                    setImmersive(a, false);
                    Toast.makeText(a, "Game data is ready to play", Toast.LENGTH_SHORT).show();
                    ReadyCallback cb = readyCallback;
                    if (cb != null && !a.isFinishing()) cb.onReady();
                } else if (s.phase == GameDataDownloadService.PHASE_FAILED) {
                    unregisterProgressUi();
                    try { if (ui.dialog.isShowing()) ui.dialog.dismiss(); } catch (Exception ignored) {}
                    if (!a.isFinishing()) {
                        new AlertDialog.Builder(a)
                                .setTitle("Download Failed")
                                .setMessage(s.error == null ? "Please try again." : s.error)
                                .setCancelable(false)
                                .setPositiveButton("RETRY", (x, w) -> {
                                    registerProgressUi(a);
                                    GameDataDownloadService.autoResume(a);
                                })
                                .setNegativeButton("EXIT", (x, w) -> a.finishAffinity())
                                .show();
                    }
                }
            });
        };
        GameDataDownloadService.addListener(l);
        progressListener = l;
    }

    private static void unregisterProgressUi() {
        if (progressListener != null) {
            GameDataDownloadService.removeListener(progressListener);
            progressListener = null;
        }
    }

    private static String phaseLabel(int p) {
        switch (p) {
            case GameDataDownloadService.PHASE_CONNECT:  return "Preparing download...";
            case GameDataDownloadService.PHASE_DOWNLOAD: return "Downloading game data...";
            case GameDataDownloadService.PHASE_EXTRACT:  return "Extracting data...";
            case GameDataDownloadService.PHASE_DONE:     return "Done";
            default: return "Waiting...";
        }
    }

    /**
     * Called by GameDataDownloadService when its download completes: verify,
     * extract, sentinel-check and write the .data_ready marker.
     */
    public static void finalizeGameDataInstall(Context c, File zipFile, String version, String sentinel) throws Exception {
        try (ZipFile zip = new ZipFile(zipFile)) {
            int totalEntries = zip.size();
            if (totalEntries <= 0) throw new Exception("Zip file is empty or corrupted.");
            java.util.ArrayList<String> names = new java.util.ArrayList<>(totalEntries);
            Enumeration<? extends ZipEntry> scan = zip.entries();
            while (scan.hasMoreElements()) names.add(scan.nextElement().getName());
            final String stripPrefix = detectStripPrefix(names);

            File root = c.getExternalFilesDir(null);
            if (root == null) throw new Exception("Storage is unavailable.");
            final String rootCanon = root.getCanonicalPath() + File.separator;

            Enumeration<? extends ZipEntry> en = zip.entries();
            byte[] buf = new byte[128 * 1024];
            while (en.hasMoreElements()) {
                ZipEntry e = en.nextElement();
                String name = e.getName();
                if (!stripPrefix.isEmpty()) {
                    if (!name.startsWith(stripPrefix)) continue;
                    name = name.substring(stripPrefix.length());
                }
                if (name.isEmpty()) continue;
                File target = new File(root, name);
                String canon = target.getCanonicalPath();
                if (!canon.startsWith(rootCanon) && !canon.equals(root.getCanonicalPath())) {
                    throw new Exception("Invalid zip entry: " + name);
                }
                if (e.isDirectory()) {
                    target.mkdirs();
                } else {
                    File parent = target.getParentFile();
                    if (parent != null && !parent.exists()) parent.mkdirs();
                    try (InputStream in = new BufferedInputStream(zip.getInputStream(e));
                         OutputStream os = new BufferedOutputStream(new FileOutputStream(target))) {
                        int n;
                        while ((n = in.read(buf)) != -1) os.write(buf, 0, n);
                    }
                }
            }
        }

        if (sentinel != null && !sentinel.isEmpty()
                && !new File(c.getExternalFilesDir(null), sentinel).exists()) {
            throw new Exception("Incomplete data after extraction (missing sentinel).");
        }

        DataInfo done = new DataInfo();
        done.version = version;
        markInstalled(c, done);
    }

    /** Plain GET used by the service to resolve MediaFire pages. */
    public static String httpGet(String address) throws Exception {
        return getText(address);
    }

    private static String detectStripPrefix(java.util.List<String> names) {
        String firstSeg = null;
        for (String n : names) {
            int slash = n.indexOf('/');
            if (slash <= 0) return "";
            String seg = n.substring(0, slash + 1);
            if (firstSeg == null) firstSeg = seg;
            else if (!firstSeg.equals(seg)) return "";
        }
        return firstSeg == null ? "" : firstSeg;
    }

    private static String fmtBytes(long n) {
        if (n < 1024) return n + " B";
        String[] u = {"B", "KB", "MB", "GB"};
        int i = 0;
        double v = n;
        while (v >= 1024 && i < u.length - 1) {
            v /= 1024;
            i++;
        }
        return String.format(Locale.US, i == 0 ? "%.0f %s" : "%.2f %s", v, u[i]);
    }

    private static JSONObject getJson(String address) throws Exception {
        return new JSONObject(getText(address));
    }

    private static String getText(String address) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(address).openConnection();
        c.setConnectTimeout(15000);
        c.setReadTimeout(30000);
        // Non-browser UA: MediaFire embeds the direct download link in HTML served to non-browser clients.
        c.setRequestProperty("User-Agent", "M-SAMP-Launcher");
        c.setRequestProperty("Accept", "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8");
        c.setInstanceFollowRedirects(true);
        try (InputStream in = new BufferedInputStream(c.getInputStream());
             BufferedReader r = new BufferedReader(new InputStreamReader(in, "UTF-8"))) {
            StringBuilder b = new StringBuilder();
            char[] buf = new char[8192];
            int n;
            while ((n = r.read(buf)) != -1) b.append(buf, 0, n);
            return b.toString();
        } finally {
            c.disconnect();
        }
    }

    private static LinearLayout panel(Activity a) {
        LinearLayout l = new LinearLayout(a);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER_HORIZONTAL);
        l.setBackground(shape(CARD, 22));
        return l;
    }

    private static TextView text(Activity a, String s, int size, boolean bold) {
        TextView t = new TextView(a);
        t.setText(s);
        t.setTextColor(WHITE);
        t.setTextSize(size);
        if (bold) t.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        return t;
    }

    private static Button button(Activity a, String s) {
        Button b = new Button(a);
        b.setText(s);
        b.setTextColor(Color.rgb(20, 24, 31));
        b.setTextSize(15);
        b.setAllCaps(false);
        b.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        b.setBackground(shape(ACCENT, 14));
        b.setPadding(dp(a, 12), dp(a, 10), dp(a, 12), dp(a, 10));
        b.setMinHeight(dp(a, 52));
        return b;
    }

    private static ImageView iconView(Activity a, int resId, int sizeDp) {
        ImageView iv = new ImageView(a);
        iv.setImageResource(resId);
        iv.setColorFilter(ACCENT);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(a, sizeDp), dp(a, sizeDp));
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        iv.setLayoutParams(lp);
        return iv;
    }

    private static void setImmersive(Activity a, boolean on) {
        if (a == null || a.isFinishing()) return;
        MAIN.post(() -> {
            try {
                android.view.Window w = a.getWindow();
                if (android.os.Build.VERSION.SDK_INT >= 30) {
                    android.view.WindowInsetsController c = w.getInsetsController();
                    if (c != null) {
                        if (on) {
                            c.hide(android.view.WindowInsets.Type.navigationBars());
                            c.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                        } else {
                            c.show(android.view.WindowInsets.Type.navigationBars());
                        }
                    }
                } else {
                    android.view.View d = w.getDecorView();
                    if (on) d.setSystemUiVisibility(android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
                    else d.setSystemUiVisibility(android.view.View.View.SYSTEM_UI_FLAG_VISIBLE);
                }
            } catch (Exception ignored) {}
        });
    }

    private static GradientDrawable shape(int color, int radius) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(radius);
        return d;
    }

    private static void addGap(Activity a, LinearLayout l, int h) {
        View v = new View(a);
        l.addView(v, new LinearLayout.LayoutParams(1, dp(a, h)));
    }

    private static int dp(Activity a, int n) {
        return (int) (n * a.getResources().getDisplayMetrics().density + 0.5f);
    }

    private static void styleWindow(Activity a, AlertDialog d) {
        if (d.getWindow() != null) {
            d.getWindow().setBackgroundDrawableResource(android.R.color.transparent);
            d.getWindow().setLayout(Math.min(a.getResources().getDisplayMetrics().widthPixels - dp(a, 40), dp(a, 440)), -2);
        }
    }
}
