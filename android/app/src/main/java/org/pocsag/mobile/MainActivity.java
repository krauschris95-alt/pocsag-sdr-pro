package org.pocsag.mobile;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.widget.*;
import org.json.JSONArray;
import org.json.JSONObject;
import java.time.OffsetDateTime;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.util.*;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class MainActivity extends Activity {
    private static final int BG=0xff030e1e, PANEL=0xe504172c, BLUE=0xff0055ad, CYAN=0xff13cfff,
        WHITE=0xfff4f8ff, MUTED=0xff9cb9d0, GREEN=0xff69ec31;
    private static final int CACHE_LIMIT=1000;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final ExecutorService io=Executors.newSingleThreadExecutor();
    private final TreeMap<Long,RemoteApi.Message> cache=new TreeMap<>();
    private final TreeMap<Long,RemoteApi.Message> history=new TreeMap<>();
    private boolean readingHistory=false;
    private static final DateTimeFormatter LOCAL_TIME=DateTimeFormatter.ofPattern("HH:mm:ss")
            .withZone(ZoneId.of("Europe/Brussels"));
    private final LinkedHashMap<Integer,Favorite> favorites=new LinkedHashMap<>();
    private final ArrayList<RemoteApi.Message> shown=new ArrayList<>();
    private SharedPreferences prefs;
    private String host="",token="",state="Non connecté";
    private RemoteApi.Access access; private boolean authRejected=false;
    private boolean running=false,fetching=false,selected=false,settings=false,historyExhausted=false;
    private long generation=0; private Long tail=null;
    private TextView status,footer; private ListView list; private BaseAdapter adapter;
    private LinearLayout root;
    private static final class Favorite {
        int ric,color;String alias;boolean enabled,notify;
        Favorite(int r,String a,int c,boolean e){ric=r;alias=a;color=c;enabled=e;}
    }
    private final Runnable tick=new Runnable(){@Override public void run(){if(!running)return;fetch(false);ui.postDelayed(this,2000);}};
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        if(android.os.Build.VERSION.SDK_INT>=30){
            getWindow().setDecorFitsSystemWindows(false);
        }else{
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    |View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
        if(android.os.Build.VERSION.SDK_INT>=29)getWindow().setNavigationBarContrastEnforced(false);
        prefs=getSharedPreferences("personal_config",MODE_PRIVATE);host=prefs.getString("pcName","");token=host.isEmpty()?"":SecretStore.load(prefs);
        archive=FavoriteArchive.get(this);loadFavorites();showMessages();
    }
    @Override protected void onStart(){super.onStart();running=true;ui.post(tick);refreshMine();}
    @Override protected void onStop(){running=false;ui.removeCallbacks(tick);ui.removeCallbacks(recover);recoveryScheduled=false;super.onStop();}
    @Override protected void onDestroy(){generation++;ui.removeCallbacksAndMessages(null);io.shutdownNow();disk.shutdown();sync.shutdownNow();super.onDestroy();}
    @Override public void onBackPressed(){if(settings)showMessages();else super.onBackPressed();}
    private int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    private GradientDrawable shape(int color,int border,int radius){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));if(border!=0)d.setStroke(dp(1),border);return d;}
    private TextView text(String s,int size,int color,boolean bold){
        TextView t=new TextView(this);t.setText(s);t.setTextSize(size);t.setTextColor(color);t.setTypeface(Typeface.create("sans-serif-condensed",bold?Typeface.BOLD:Typeface.NORMAL));t.setGravity(Gravity.CENTER_VERTICAL);return t;
    }
    private LinearLayout vertical(){LinearLayout v=new LinearLayout(this);v.setOrientation(LinearLayout.VERTICAL);return v;}
    private LinearLayout horizontal(){LinearLayout v=new LinearLayout(this);v.setGravity(Gravity.CENTER_VERTICAL);return v;}
    private TextView action(String label,Runnable click){
        TextView t=text(label,16,WHITE,true);t.setGravity(Gravity.CENTER);t.setPadding(dp(9),dp(10),dp(9),dp(10));t.setMinHeight(dp(48));t.setBackground(shape(PANEL,0xff1d6b9f,8));
        t.setOnClickListener(v->click.run());t.setFocusable(true);return t;
    }
    private final ExecutorService disk=Executors.newSingleThreadExecutor();
    private final ExecutorService sync=Executors.newSingleThreadExecutor();
    private final Set<Long> marked=new HashSet<>();
    private volatile long viewTicket;
    private long localBefore;
    private boolean syncing,archiveError,recoveryScheduled;
    private final ArrayDeque<Long> trail=new ArrayDeque<>();
    private final Runnable recover=()->{recoveryScheduled=false;catchUp();};
    private FavoriteArchive archive;
    private void archiveFailure(){
        if(!archiveError&&!isDestroyed()){
            archiveError=true;
            Toast.makeText(this,"Historique local indisponible. Vérifiez le stockage du GSM.",Toast.LENGTH_LONG).show();
        }
    }
    private void retain(String pc,List<RemoteApi.Message> messages){
        if(messages.isEmpty()||pc.isEmpty()||favorites.isEmpty())return;
        Set<Integer> codes=new HashSet<>(favorites.keySet());
        disk.execute(()->{
            try{
                archive.save(pc,codes,messages);
                ui.post(()->{if(pc.equals(host))refreshMine();});
            }catch(Exception e){ui.post(this::archiveFailure);}
        });
    }
    private void refreshMine(){
        if(selected&&!settings&&marked.isEmpty()&&!isDestroyed())loadLocal();
    }
    private void catchUp(){
        if(!running||syncing||access==null||authRejected||favorites.isEmpty()||tail==null)return;
        syncing=true;
        String pc=host;RemoteApi.Access session=access;long latest=tail,epoch=generation;
        SortedSet<Integer> codes=new TreeSet<>(favorites.keySet());
        sync.execute(()->{
            boolean again=false,changed=false,forwardRead=false;
            try{
                FavoriteArchive.Range range=archive.range(pc,codes);
                boolean ahead=range!=null&&range.high<latest;
                forwardRead=ahead||range==null;
                if(range==null||ahead||range.low>0){
                    RemoteApi.Page page=RemoteApi.page(session,ahead?range.high:null,
                            range!=null&&!ahead?range.low:null);
                    if(!Thread.currentThread().isInterrupted()){
                        changed=archive.merge(pc,codes,page,range,ahead)>0;
                        again=page.more||ahead;
                    }
                }
            }catch(java.io.IOException|SecurityException retry){ /* Live requests manage authentication. */ }
            catch(Exception e){ui.post(this::archiveFailure);}
            boolean more=again,refresh=changed,rangeAdvanced=forwardRead;
            ui.post(()->{
                syncing=false;
                if(isDestroyed()||epoch!=generation||!pc.equals(host))return;
                if(refresh&&(localBefore!=0||shown.size()<80||rangeAdvanced))refreshMine();
                if(running&&more){ui.removeCallbacks(recover);recoveryScheduled=true;ui.postDelayed(recover,1200);}
            });
        });
    }
    private void loadLocal(){
        long ticket=++viewTicket,cutoff=localBefore;
        String pc=host;Set<Integer> active=new HashSet<>();
        for(Favorite f:favorites.values())if(f.enabled)active.add(f.ric);
        disk.execute(()->{
            try{
                if(ticket!=viewTicket)return;
                List<RemoteApi.Message> page=archive.read(pc,active,cutoff,80);
                ui.post(()->{
                    if(ticket!=viewTicket||isDestroyed()||!selected||settings||!pc.equals(host)||!marked.isEmpty())return;
                    if(page.isEmpty()&&cutoff>0){previousLocal();return;}
                    if(sameRows(page))return;
                    int first=list.getFirstVisiblePosition();
                    long anchor=first>0&&first<shown.size()?shown.get(first).id:0;
                    int y=list.getChildCount()==0?0:list.getChildAt(0).getTop();
                    shown.clear();shown.addAll(page);adapter.notifyDataSetChanged();
                    if(anchor!=0)for(int i=0;i<page.size();i++)if(page.get(i).id==anchor){list.setSelectionFromTop(i,y);break;}
                    footer.setText("Historique local · "+page.size()+" messages sur cette page");
                });
            }catch(Exception e){ui.post(this::archiveFailure);}
        });
    }
    private boolean sameRows(List<RemoteApi.Message> page){
        if(page.size()!=shown.size())return false;
        for(int i=0;i<page.size();i++)if(page.get(i).id!=shown.get(i).id)return false;
        return true;
    }
    private void previousLocal(){
        localBefore=trail.isEmpty()?0:trail.pop();
        marked.clear();shown.clear();adapter.notifyDataSetChanged();loadLocal();
    }
    private void localMenu(){
        String[] items={"Connexion","Messages précédents","Messages plus récents","Retour au direct",
                "Supprimer la sélection ("+marked.size()+")","Annuler la sélection","Supprimer tout sur ce GSM"};
        new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle(footer.getText()).setItems(items,(d,i)->{
            if(i==0){connectionDialog();return;}
            if(i==4){if(!marked.isEmpty())confirmRemoval(false);return;}
            if(i==6){if(!host.isEmpty())confirmRemoval(true);return;}
            marked.clear();adapter.notifyDataSetChanged();
            if(i==1){
                if(shown.size()<80){Toast.makeText(this,"Fin de l’historique local disponible",Toast.LENGTH_SHORT).show();return;}
                trail.push(localBefore);localBefore=shown.get(shown.size()-1).id;
            }else if(i==2){previousLocal();return;}
            else if(i==3){trail.clear();localBefore=0;}
            else {loadLocal();return;}
            shown.clear();adapter.notifyDataSetChanged();loadLocal();
        }).show();
    }
    private void mark(long id){
        if(!marked.add(id))marked.remove(id);
        adapter.notifyDataSetChanged();
        footer.setText("Sélection · "+marked.size());
        if(marked.isEmpty())loadLocal();
    }
    private void longPress(long id){
        if(!marked.isEmpty()){mark(id);return;}
        new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Mes capcodes")
            .setItems(new String[]{"Supprimer ce message","Sélectionner plusieurs messages","Supprimer tout sur ce GSM"},(d,i)->{
                if(i==2){confirmRemoval(true);return;}
                if(i==0)confirmRemoval(false,Collections.singleton(id));
                else {mark(id);Toast.makeText(this,"Touchez les messages puis ⋮ → Supprimer la sélection",Toast.LENGTH_LONG).show();}
            }).show();
    }
    private void confirmRemoval(boolean all){
        confirmRemoval(all,all?null:new HashSet<>(marked));
    }
    private void confirmRemoval(boolean all,Set<Long> ids){
        String pc=host;
        new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Suppression locale")
            .setMessage((all?"Supprimer tout l’historique local de ce PC, même les capcodes désactivés":
                "Supprimer "+ids.size()+" message(s) de ce GSM")+" ? Le PC et les autres appareils restent inchangés.")
            .setNegativeButton("Annuler",null).setPositiveButton("Supprimer",(d,w)->disk.execute(()->{
                try{
                    archive.remove(pc,ids);
                    ui.post(()->{
                        if(isDestroyed()||!pc.equals(host))return;
                        marked.clear();if(all){trail.clear();localBefore=0;}
                        refreshMine();
                    });
                }catch(Exception e){ui.post(this::archiveFailure);}
            })).show();
    }

    private void root(String title,boolean back){
        root=vertical();FrameLayout screen=new FrameLayout(this);screen.setBackgroundColor(BG);
        PagerBackground background=new PagerBackground(this);
        screen.addView(background,new FrameLayout.LayoutParams(-1,-1));
        View shade=new View(this);shade.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[]{0x99030e1e,0x55021432,0x33071832,0x44030e1e}));
        screen.addView(shade);screen.addView(root,new FrameLayout.LayoutParams(-1,-1));
        if(android.os.Build.VERSION.SDK_INT>=30)root.setOnApplyWindowInsetsListener((v,insets)->{
            android.graphics.Insets bars=insets.getInsets(WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout()|WindowInsets.Type.ime());
            v.setPadding(dp(8)+bars.left,bars.top,dp(8)+bars.right,bars.bottom);return insets;
        });
        else root.setOnApplyWindowInsetsListener((v,insets)->{v.setPadding(dp(8)+insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                dp(8)+insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());return insets;});
        LinearLayout top=horizontal();top.setBackground(shape(0xb0031024,0,9));TextView icon=action(back?"‹":"☰",()->{if(back)showMessages();else showSettings();});top.addView(icon,new LinearLayout.LayoutParams(dp(48),dp(48)));
        icon.setBackgroundColor(Color.TRANSPARENT);icon.setTextSize(24);
        ImageView logo=new ImageView(this);logo.setImageResource(R.drawable.alerte_icone);logo.setContentDescription("POCSAG");
        top.addView(logo,new LinearLayout.LayoutParams(dp(46),dp(46)));
        LinearLayout names=vertical();names.setPadding(dp(6),dp(3),0,dp(3));names.addView(text(title,18,WHITE,true));names.addView(text(back?"Gestion des capcodes (Android)":"Client distant – Belgique",14,WHITE,false));top.addView(names,new LinearLayout.LayoutParams(0,-2,1));
        if(!back){
            TextView gear=action("⚙",this::showSettings);gear.setTextSize(23);gear.setBackgroundColor(Color.TRANSPARENT);
            gear.setContentDescription("Paramètres");top.addView(gear,new LinearLayout.LayoutParams(dp(42),dp(48)));
            TextView more=action("⋮",()->{if(selected){localMenu();return;}new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle(footer.getText()).setItems(
                new String[]{"Connexion","Messages précédents","Retour au direct"},(d,i)->{
                if(i==0)connectionDialog();else if(i==1)fetch(true);else{readingHistory=false;history.clear();historyExhausted=false;render();list.setSelection(0);}
            }).show();});more.setBackgroundColor(Color.TRANSPARENT);more.setTextSize(24);more.setContentDescription("Historique et connexion");
            top.addView(more,new LinearLayout.LayoutParams(dp(34),dp(48)));
        }
        root.addView(top);setContentView(screen);
    }
    private void showMessages(){
        viewTicket++;marked.clear();trail.clear();localBefore=0;shown.clear();settings=false;root("POCSAG SDR Mobile",false);
        status=text(state,14,MUTED,true);status.setPadding(dp(9),dp(8),dp(9),dp(8));status.setOnClickListener(v->connectionDialog());root.addView(status,new LinearLayout.LayoutParams(-1,-2));updateStatus(state);
        LinearLayout tabs=horizontal();TextView all=action("Toute la Belgique\nMessages lisibles",()->switchTab(false)),mine=action("Mes capcodes\n(Sélectionnés)",()->switchTab(true));
        tabs.setPadding(0,dp(9),0,dp(9));
        for(TextView tab:new TextView[]{all,mine}){
            boolean active=(tab==mine)==selected;
            GradientDrawable tile=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                active?new int[]{0xff018bff,0xff0030a8,0xff0055ea}:new int[]{PANEL,0xe0031227});
            tile.setCornerRadius(dp(10));tile.setStroke(dp(1),active?CYAN:0xff1d6b9f);
            tab.setBackground(tile);tab.setTextSize(15);tab.setPadding(dp(4),dp(7),dp(4),dp(7));
            tab.setCompoundDrawablesWithIntrinsicBounds(tab==all?android.R.drawable.ic_menu_sort_by_size:android.R.drawable.ic_menu_myplaces,0,0,0);
        }
        tabs.addView(all,new LinearLayout.LayoutParams(0,-2,1));LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,-2,1);p.leftMargin=dp(4);tabs.addView(mine,p);root.addView(tabs);
        list=new ListView(this);list.setDivider(new android.graphics.drawable.ColorDrawable(Color.TRANSPARENT));list.setDividerHeight(dp(6));list.setCacheColorHint(Color.TRANSPARENT);list.setBackgroundColor(Color.TRANSPARENT);list.setChoiceMode(ListView.CHOICE_MODE_NONE);
        adapter=new BaseAdapter(){
            @Override public int getCount(){return shown.size();}
            @Override public Object getItem(int i){return shown.get(i);}
            @Override public long getItemId(int i){return shown.get(i).id;}
            @Override public boolean hasStableIds(){return true;}
            @Override public View getView(int i,View current,ViewGroup parent){
                RemoteApi.Message m=shown.get(i);LinearLayout row=vertical();row.setBackground(shape(marked.contains(m.id)?0xf0054897:PANEL,marked.contains(m.id)?CYAN:0xff126196,12));row.setPadding(dp(10),dp(6),dp(10),dp(8));
                LinearLayout meta=horizontal();row.addView(meta);
                Favorite f=favorites.get(m.ric);String alias=f==null?"—":f.alias;
                String time=m.timestamp;try{time=LOCAL_TIME.format(OffsetDateTime.parse(m.timestamp));}catch(Exception ignored){}
                cell(meta,"✉  "+time,.35f,15,false,WHITE);
                TextView ric=cell(meta,String.format(Locale.ROOT,"%07d",m.ric),.28f,16,true,WHITE);
                ric.setGravity(Gravity.CENTER);ric.setBackground(shape(f==null?BLUE:f.color,0,6));
                cell(meta,alias,.37f,15,false,WHITE).setGravity(Gravity.CENTER);
                TextView full=text(m.text,18,WHITE,true);full.setGravity(Gravity.CENTER);full.setTextIsSelectable(!selected);full.setSingleLine(false);
                row.addView(full,new LinearLayout.LayoutParams(-1,-2));
                // No maxLines and no ellipsize: the complete message is always in the list.
                if(selected){
                    row.setOnLongClickListener(v->{longPress(m.id);return true;});
                    row.setOnClickListener(v->{if(!marked.isEmpty())mark(m.id);});
                }
                return row;
            }
        };
        list.setAdapter(adapter);root.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        footer=text(selected?"Historique local · Mes capcodes":"",13,MUTED,true);render();
    }
    private TextView cell(LinearLayout row,String value,float weight,int size,boolean bold,int color){
        TextView t=text(value,size,color,bold);t.setGravity(Gravity.TOP|Gravity.START);t.setPadding(dp(4),dp(4),dp(4),dp(4));t.setSingleLine(false);
        row.addView(t,new LinearLayout.LayoutParams(0,-2,weight));return t;
    }
    private void resetLocalView(){
        viewTicket++;marked.clear();trail.clear();localBefore=0;
        if(selected){shown.clear();adapter.notifyDataSetChanged();}
    }
    private void switchTab(boolean next){if(selected!=next){selected=next;showMessages();}}
    private void updateStatus(String value){
        state=value;
        if(!settings&&status!=null){status.setText(value.startsWith("Connecté")?"●   "+value:value);boolean ok=value.startsWith("Connecté");status.setTextColor(ok?GREEN:MUTED);status.setBackground(shape(ok?0xff042515:PANEL,ok?GREEN:0xff1d6b9f,8));}
    }
    private void render(){
        if(settings||adapter==null)return;
        if(selected){refreshMine();return;}
        long anchor=0;int offset=0;boolean top=list.getFirstVisiblePosition()==0;
        if(!shown.isEmpty()&&list.getChildCount()>0&&!top&&list.getFirstVisiblePosition()<shown.size()){anchor=shown.get(list.getFirstVisiblePosition()).id;offset=list.getChildAt(0).getTop();}
        shown.clear();
        for(RemoteApi.Message m:(readingHistory?history:cache).descendingMap().values()){Favorite f=favorites.get(m.ric);if(!selected||(f!=null&&f.enabled))shown.add(m);}
        adapter.notifyDataSetChanged();
        if(anchor>0)for(int i=0;i<shown.size();i++)if(shown.get(i).id==anchor){list.setSelectionFromTop(i,offset);break;}
        footer.setText((readingHistory?"Historique · ":"Direct · ")+(selected?"Capcodes actifs : "+favorites.values().stream().filter(f->f.enabled).count()+"  |  ":"")+"Messages affichés : "+shown.size());
    }
    private void fetch(boolean older){
        if(!running||fetching||authRejected)return;
        if(host.isEmpty()||token.isEmpty()){updateStatus("Non connecté · Configurer la connexion personnelle");return;}
        if(older&&(cache.isEmpty()||historyExhausted)){Toast.makeText(this,"Aucun autre message dans l’historique disponible.",Toast.LENGTH_SHORT).show();return;}

        fetching=true;long requestGeneration=generation;String address=host,key=token;RemoteApi.Access prior=access;Long after=older?null:tail,before=older?(readingHistory?history:cache).firstKey():null;
        if(older&&!readingHistory){history.clear();history.putAll(cache);readingHistory=true;render();}
        io.execute(()->{
            try {
                RemoteApi.Access resolved=prior!=null?prior:RemoteApi.resolve(address,key);
                RemoteApi.Page page=RemoteApi.page(resolved,after,before);
                ui.post(()->{if(requestGeneration!=generation)return;fetching=false;access=resolved;
                    retain(address,page.messages);
                    if(!older){
                        tail=page.next;
                        if(!syncing&&!recoveryScheduled)catchUp();
                    }
                    if(older){
                        if(!readingHistory)return;
                        historyExhausted=!page.more;
                        for(RemoteApi.Message m:page.messages)history.put(m.id,m);
                        while(history.size()>CACHE_LIMIT)history.pollLastEntry();
                        render();
                        if(!page.messages.isEmpty()&&!settings){
                            long newest=page.messages.get(page.messages.size()-1).id;
                            for(int i=0;i<shown.size();i++)if(shown.get(i).id<=newest){list.setSelection(i);break;}
                        }
                        return;
                    }
                    for(RemoteApi.Message m:page.messages)cache.put(m.id,m);
                    while(cache.size()>CACHE_LIMIT)cache.pollFirstEntry();
                    String name=address;
                    String frequency=cache.isEmpty()?"":String.format(Locale.ROOT," (%.6f MHz)",cache.lastEntry().getValue().frequency/1e6);
                    updateStatus("Connecté : "+name+frequency);if(!selected&&!readingHistory&&!page.messages.isEmpty())render();
                    if(!older&&page.more&&after!=null&&running)ui.post(()->fetch(false));
                });
            }catch(Exception e){ui.post(()->{if(requestGeneration!=generation)return;fetching=false;if(e instanceof RemoteApi.Expired)access=null;updateStatus(e instanceof SecurityException?"Accès refusé ou limité · Vérifier le nom et le mot de passe":"Déconnecté · Nouvelle tentative automatique");if(e instanceof SecurityException){authRejected=true;access=null;cache.clear();history.clear();readingHistory=false;tail=null;render();}});}
        });
    }
    private void stopAlerts(){
        prefs.edit().putBoolean("alerts",false).apply();
        stopService(new Intent(this,AlertService.class));
        getSystemService(android.app.NotificationManager.class).cancelAll();
    }
    private void startAlerts(){
        if(host.isEmpty()||token.isEmpty()||authRejected){
            Toast.makeText(this,"Connectez d’abord votre PC.",Toast.LENGTH_LONG).show();return;
        }
        if(android.os.Build.VERSION.SDK_INT>=33 && checkSelfPermission(android.Manifest.permission.POST_NOTIFICATIONS)
                !=android.content.pm.PackageManager.PERMISSION_GRANTED){
            requestPermissions(new String[]{android.Manifest.permission.POST_NOTIFICATIONS},42);return;
        }
        try{
            prefs.edit().putBoolean("alerts",true).apply();
            startForegroundService(new Intent(this,AlertService.class));
        }catch(RuntimeException unavailable){
            prefs.edit().putBoolean("alerts",false).apply();
            Toast.makeText(this,"Android a refusé la surveillance en arrière-plan.",Toast.LENGTH_LONG).show();
        }
        showSettings();
    }
    @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] results){
        super.onRequestPermissionsResult(request,permissions,results);
        if(request==42 && results.length>0 && results[0]==android.content.pm.PackageManager.PERMISSION_GRANTED)startAlerts();
    }
    private void showSettings(){
        settings=true;root("Paramètres",true);ScrollView scroll=new ScrollView(this);LinearLayout content=vertical();
        content.setBackground(shape(0xc5031024,0x9953a0cf,12));content.setPadding(dp(8),dp(8),dp(8),dp(8));
        scroll.addView(content);root.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        content.addView(action("Choisir mes capcodes / alias et couleurs",this::favoriteDialog));
        content.addView(action("Connexion au serveur",this::connectionDialog));
        content.addView(action(prefs.getBoolean("alerts",false)?"Arrêter les notifications":"Activer les notifications",()->{
            if(prefs.getBoolean("alerts",false)){stopAlerts();showSettings();}else startAlerts();
        }));
        content.addView(text("Choisissez les alertes dans chaque capcode. Le son et la vibration se règlent dans Android après la première alerte. Android peut suspendre la réception en arrière-plan.",14,MUTED,false));
        content.addView(action("Réglages de notification Android",()->startActivity(new Intent(android.provider.Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(android.provider.Settings.EXTRA_APP_PACKAGE,getPackageName()))));
        content.addView(action("Rechercher les mises à jour sur DNSChris",this::checkUpdate));
        content.addView(action("À propos",()->new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("POCSAG SDR Mobile").setMessage("Version "+version()+" — client personnel.\nLes capcodes enregistrés restent sur ce téléphone.").setPositiveButton("Fermer",null).show()));
        TextView heading=text("Mes capcodes enregistrés ("+favorites.size()+")",18,WHITE,true);heading.setPadding(dp(8),dp(12),0,dp(8));content.addView(heading);
        for(Favorite f:favorites.values()){
            LinearLayout row=horizontal();row.setPadding(dp(5),dp(4),dp(5),dp(4));row.setBackground(shape(PANEL,0xff16517b,5));
            TextView code=text(String.format(Locale.ROOT,"%07d",f.ric),16,WHITE,true);code.setPadding(dp(5),dp(6),dp(5),dp(6));code.setBackground(shape(f.color,0,5));row.addView(code);
            TextView alias=text(f.alias,16,WHITE,false);alias.setPadding(dp(8),0,0,0);row.addView(alias,new LinearLayout.LayoutParams(0,-2,1));alias.setOnClickListener(v->editFavorite(f));
            Switch enabled=new Switch(this);enabled.setChecked(f.enabled);enabled.setContentDescription("Activer "+f.alias);enabled.setOnCheckedChangeListener((b,on)->{f.enabled=on;saveFavorites();});row.addView(enabled);
            TextView del=action("×",()->new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Supprimer ce capcode ?").setPositiveButton("Supprimer",(d,w)->{favorites.remove(f.ric);saveFavorites();showSettings();}).setNegativeButton("Annuler",null).show());del.setContentDescription("Supprimer "+f.alias);row.addView(del,new LinearLayout.LayoutParams(dp(44),-2));content.addView(row);
        }
        content.addView(action("+ Ajouter un capcode",()->editFavorite(null)));
    }
    private void favoriteDialog(){if(favorites.isEmpty()){editFavorite(null);return;}String[] labels=favorites.values().stream().map(f->String.format(Locale.ROOT,"%07d · %s",f.ric,f.alias)).toArray(String[]::new);new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Choisir mes capcodes").setItems(labels,(d,i)->editFavorite(new ArrayList<>(favorites.values()).get(i))).setPositiveButton("Ajouter",(d,i)->editFavorite(null)).setNegativeButton("Fermer",null).show();}
    private ScrollView scrollForm(View form){
        ScrollView scroll=new ScrollView(this);
        scroll.addView(form);
        return scroll;
    }
    private void editFavorite(Favorite old){
        LinearLayout form=vertical();form.setPadding(dp(20),dp(6),dp(20),dp(6));
        EditText code=new EditText(this);code.setHint("Capcode numérique");code.setInputType(InputType.TYPE_CLASS_NUMBER);if(old!=null)code.setText(String.valueOf(old.ric));form.addView(code);
        EditText alias=new EditText(this);alias.setHint("Alias personnel");if(old!=null)alias.setText(old.alias);form.addView(alias);
        String[] names={"Bleu","Rouge","Violet","Vert","Orange"};int[] colors={0xff075ac6,0xffbd1433,0xff7735d2,0xff22763b,0xffa35415};
        Spinner spinner=new Spinner(this);spinner.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_spinner_dropdown_item,names));if(old!=null)for(int i=0;i<colors.length;i++)if(colors[i]==old.color)spinner.setSelection(i);form.addView(spinner);
        CheckBox notifyBox=new CheckBox(this);
        notifyBox.setText("Notifier les nouveaux messages de ce capcode");
        notifyBox.setChecked(old!=null && old.notify);
        form.addView(notifyBox);
        AlertDialog d=new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle(old==null?"Ajouter un capcode":"Modifier le capcode").setView(scrollForm(form)).setPositiveButton("Enregistrer",null).setNegativeButton("Annuler",null).create();
        d.setOnShowListener(v->d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(btn->{try{
            int ric=Integer.parseInt(code.getText().toString());if(ric<0||ric>2097151)throw new Exception();
            if(favorites.containsKey(ric)&&(old==null||old.ric!=ric)){code.setError("Capcode déjà enregistré");return;}
            if(old!=null)favorites.remove(old.ric);String name=alias.getText().toString().trim();favorites.put(ric,new Favorite(ric,name.isEmpty()?String.format(Locale.ROOT,"%07d",ric):name,colors[spinner.getSelectedItemPosition()],old==null||old.enabled));favorites.get(ric).notify=notifyBox.isChecked();saveFavorites();d.dismiss();showSettings();
        }catch(Exception e){code.setError("Capcode entre 0 et 2097151");}}));d.show();
    }
    private void connectionDialog(){
        LinearLayout form=vertical();form.setPadding(dp(20),dp(6),dp(20),dp(6));
        EditText url=new EditText(this);url.setHint("Nom du PC hôte");url.setSingleLine(true);url.setInputType(InputType.TYPE_CLASS_TEXT);url.setText(host);form.addView(url);
        EditText secret=new EditText(this);secret.setHint("Mot de passe du PC · 4 caractères minimum");secret.setSingleLine(true);secret.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);secret.setFilters(new android.text.InputFilter[0]);if(RemoteApi.validCode(token))secret.setText(token);form.addView(secret);
        AlertDialog d=new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Connexion au serveur").setView(scrollForm(form)).setPositiveButton("Connecter",null).setNegativeButton("Annuler",null).setNeutralButton("Déconnecter",(a,b)->{
            stopAlerts();RemoteApi.reconnect();generation++;resetLocalView();host="";token="";prefs.edit().remove("host").remove("pcName").remove("secret").apply();fetching=false;authRejected=false;access=null;cache.clear();history.clear();readingHistory=false;tail=null;historyExhausted=false;updateStatus("Non connecté");render();
        }).create();
        d.setOnShowListener(v->d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(btn->{String address=url.getText().toString().trim(),key=secret.getText().toString();if(!RemoteApi.validName(address)){url.setError("Nom du PC : lettres, chiffres, - ou _");return;}
            if(!RemoteApi.validCode(key)){secret.setError("4 caractères minimum");return;}
            stopAlerts();try{SecretStore.save(prefs,key);}catch(Exception e){secret.setError("Stockage de la clé impossible");return;}
            prefs.edit().putString("pcName",address).remove("host").apply();RemoteApi.reconnect();generation++;resetLocalView();host=address;token=key;fetching=false;authRejected=false;access=null;cache.clear();history.clear();readingHistory=false;tail=null;historyExhausted=false;d.dismiss();updateStatus("Connexion en cours…");render();fetch(false);
        }));d.show();
    }
    private void saveFavorites(){try{JSONArray a=new JSONArray();for(Favorite f:favorites.values()){JSONObject o=new JSONObject();o.put("ric",f.ric);o.put("alias",f.alias);o.put("color",f.color);o.put("enabled",f.enabled);o.put("notify",f.notify);a.put(o);}prefs.edit().putString("favorites",a.toString()).apply();retain(host,new ArrayList<>(cache.values()));retain(host,new ArrayList<>(history.values()));}catch(Exception ignored){}}
    private void loadFavorites(){try{JSONArray a=new JSONArray(prefs.getString("favorites","[]"));for(int i=0;i<a.length();i++){JSONObject o=a.getJSONObject(i);int ric=o.getInt("ric");if(ric>=0&&ric<=2097151){Favorite f=new Favorite(ric,o.getString("alias"),o.getInt("color"),o.getBoolean("enabled"));f.notify=o.optBoolean("notify",false);favorites.put(ric,f);}}}catch(Exception ignored){}}
    private String version(){try{return getPackageManager().getPackageInfo(getPackageName(),0).versionName;}catch(Exception e){return BuildConfig.VERSION_NAME;}}
    private void checkUpdate(){
        Toast.makeText(this,"Recherche en ligne…",Toast.LENGTH_SHORT).show();
        String current=version();
        io.execute(()->{
            try{
                SignedUpdate update=RemoteApi.findUpdate(current);
                ui.post(()->{
                    if(isFinishing()||isDestroyed())return;
                    AlertDialog.Builder dialog=new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Mises à jour")
                            .setNegativeButton("Fermer",null);
                    if(update==null)dialog.setMessage("Version actuelle : "+current+"\nAucune version plus récente sur DNSChris.");
                    else dialog.setMessage("Version actuelle : "+current+"\nDisponible : "+update.version+"\n\n"+update.notes)
                            .setPositiveButton("Télécharger",(d,w)->download(update));
                    dialog.show();
                });
            }catch(Exception e){failure(e);}
        });
    }
    private void failure(Exception error){
        ui.post(()->{if(!isFinishing()&&!isDestroyed())Toast.makeText(this,
            error instanceof java.security.SignatureException?"Signature non vérifiable. Installation refusée.":
            "Catalogue ou téléchargement DNSChris indisponible.",Toast.LENGTH_LONG).show();});
    }
    private void download(SignedUpdate update){
        io.execute(()->{
            try{
                java.io.File apk=update.download(getCacheDir());
                ui.post(()->{
                    if(isFinishing()||isDestroyed())return;
                    new AlertDialog.Builder(this,R.style.PocsagDialog).setTitle("Version "+update.version+" vérifiée")
                        .setMessage("Ouvrir l’installateur Android ? Android vérifiera également la signature de l’application.")
                        .setNegativeButton("Annuler",null).setPositiveButton("Installer",(d,w)->{
                            try{
                                Uri uri=androidx.core.content.FileProvider.getUriForFile(this,getPackageName()+".updates",apk);
                                startActivity(new Intent(Intent.ACTION_VIEW).setDataAndType(uri,"application/vnd.android.package-archive")
                                    .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION));
                            }catch(RuntimeException e){failure(e);}
                        }).show();
                });
            }catch(Exception e){failure(e);}
        });
    }
}
