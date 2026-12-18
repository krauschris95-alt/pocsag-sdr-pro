package org.pocsag.mobile;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.os.*;
import org.json.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicBoolean;

/** Started only by the visible activity. No boot receiver, replay of archived messages. */
@android.annotation.SuppressLint("MissingPermission") // allowed() checks notification permission before posting.
public final class AlertService extends Service {
    private static final String WATCH = "watch-v1";
    private final ScheduledExecutorService network = Executors.newSingleThreadScheduledExecutor();
    private final AtomicBoolean active = new AtomicBoolean();
    private SharedPreferences prefs;
    private NotificationManager manager;
    private String pc;
    private RemoteApi.Access access;
    private final LiveCursor live=new LiveCursor();
    private LiveNetwork link;
    private int backoff = -1;
    private PendingIntent open;

    @Override public IBinder onBind(Intent intent) { return null; }

    @Override public void onCreate() {
        super.onCreate();
        link=new LiveNetwork(this,live);
        prefs = getSharedPreferences("personal_config", MODE_PRIVATE);
        manager = getSystemService(NotificationManager.class);
        manager.createNotificationChannel(new NotificationChannel(WATCH,
                "État de la connexion", NotificationManager.IMPORTANCE_LOW));
        open = PendingIntent.getActivity(this, 0,
                new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP),
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    private Notification status(String text) {
        return new Notification.Builder(this, WATCH)
                .setSmallIcon(android.R.drawable.stat_notify_sync)
                .setContentTitle("POCSAG SDR Mobile").setContentText(text)
                .setContentIntent(open).setOngoing(true).setOnlyAlertOnce(true)
                .setVisibility(Notification.VISIBILITY_SECRET).build();
    }

    @Override public int onStartCommand(Intent intent, int flags, int startId) {
        startForeground(1, status("Connexion aux alertes…"));
        if (active.compareAndSet(false,true)) {
            pc = prefs.getString("pcName", "");
            network.execute(this::poll);
        }
        return START_NOT_STICKY;
    }

    private boolean allowed() {
        return active.get() && !pc.isEmpty() && pc.equals(prefs.getString("pcName",""))
                && prefs.getBoolean("alerts",false)
                && (Build.VERSION.SDK_INT < 33 || checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                    == PackageManager.PERMISSION_GRANTED);
    }

    private void poll() {
        if (!allowed()) { stopSelf(); return; }
        int delay = 1;
        try {
            if (access == null) access = RemoteApi.resolve(pc, SecretStore.load(prefs));
            LiveCursor.Request request=live.begin(SystemClock.elapsedRealtime());
            RemoteApi.Page page = RemoteApi.page(access,request.after,null);
            java.util.List<RemoteApi.Message> fresh=live.accept(request,page,SystemClock.elapsedRealtime());
            if (!allowed()) { stopSelf(); return; }
            if(!fresh.isEmpty())try {
                FavoriteArchive.get(this).save(pc,FavoriteArchive.codes(prefs),fresh);
            } catch (Exception storageError) {
                android.util.Log.w("POCSAG","Historique local temporairement indisponible");
            }
            for(RemoteApi.Message m:fresh){
                if(live.current(request)&&allowed())notifyFavorite(m);
            }
            if (backoff != 0) manager.notify(1,status("Alertes actives"));
            backoff = 0;
            if (request.after==null || (page.more && !fresh.isEmpty())) delay = 0;
        } catch (SecurityException denied) {
            if (allowed()) {
                prefs.edit().putBoolean("alerts",false).apply();
            }
            stopSelf();
            return;
        } catch (Exception offline) {
            // Re-establish the baseline after outages instead of sounding old alerts.
            live.reset();if(offline instanceof RemoteApi.Expired)access=null;
            if (allowed() && backoff <= 0) manager.notify(1,status("Hors ligne · reconnexion automatique"));
            delay = Math.min(60,3 << Math.min(5,++backoff));
        }
        if (active.get() && !network.isShutdown()) {
            try { network.schedule(this::poll,delay,TimeUnit.SECONDS); }
            catch (RejectedExecutionException stopped) { /* service already stopped */ }
        }
    }

    private void notifyFavorite(RemoteApi.Message m) throws JSONException {
        JSONArray favorites = new JSONArray(prefs.getString("favorites","[]"));
        for (int i=0; i<favorites.length(); i++) {
            JSONObject f = favorites.getJSONObject(i);
            if (f.optInt("ric",-1)!=m.ric || !f.optBoolean("enabled") || !f.optBoolean("notify")) continue;
            String channel = "capcode-"+m.ric;
            manager.createNotificationChannel(new NotificationChannel(channel,"Capcode "+m.ric,
                    NotificationManager.IMPORTANCE_HIGH));
            Notification alert = new Notification.Builder(this,channel)
                    .setSmallIcon(android.R.drawable.stat_notify_chat)
                    .setColor(f.getInt("color")).setContentTitle(f.getString("alias"))
                    .setContentText(m.text).setStyle(new Notification.BigTextStyle().bigText(m.text))
                    .setVisibility(Notification.VISIBILITY_SECRET)
                    .setContentIntent(open).setAutoCancel(true).build();
            if (allowed()) manager.notify(channel,2,alert);
            return;
        }
    }

    @Override public void onTimeout(int startId, int type) { stopSelf(); }
    @Override public void onDestroy() {
        link.close();live.reset();active.set(false);
        network.shutdownNow();
        prefs.edit().putBoolean("alerts",false).apply();
        stopForeground(STOP_FOREGROUND_REMOVE);
        super.onDestroy();
    }
}
