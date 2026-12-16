package org.pocsag.mobile;

import android.content.Context;
import android.content.ContentValues;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.database.sqlite.SQLiteDatabase;
import android.database.sqlite.SQLiteOpenHelper;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.security.keystore.KeyProperties;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import java.util.*;
import javax.crypto.*;
import javax.crypto.spec.GCMParameterSpec;
import org.json.*;

/** One writer for the activity, background notifications and the catch-up worker.
 * A NULL payload is an explicit, permanent local deletion, never a cache miss. */
final class FavoriteArchive extends SQLiteOpenHelper {
    private static FavoriteArchive instance;
    static synchronized FavoriteArchive get(Context context) {
        if(instance==null)instance=new FavoriteArchive(context.getApplicationContext());
        return instance;
    }
    private FavoriteArchive(Context context){super(context,"capcodes.db",null,1);}
    @Override public void onCreate(SQLiteDatabase db){
        db.execSQL("CREATE TABLE inbox(pc TEXT,id INTEGER,ric INTEGER,payload BLOB,PRIMARY KEY(pc,id)) WITHOUT ROWID");
        db.execSQL("CREATE TABLE sync(pc TEXT PRIMARY KEY,codes TEXT,high INTEGER,low INTEGER)");
    }
    @Override public void onUpgrade(SQLiteDatabase db,int from,int to){
        throw new IllegalStateException("Migration inconnue");
    }
    static String scope(String pc){return pc.trim().toLowerCase(Locale.ROOT);}
    static SortedSet<Integer> codes(SharedPreferences prefs)throws JSONException{
        SortedSet<Integer> set=new TreeSet<>();
        JSONArray a=new JSONArray(prefs.getString("favorites","[]"));
        for(int i=0;i<a.length();i++)set.add(a.getJSONObject(i).getInt("ric"));
        return set;
    }
    private SecretKey key;
    private SecretKey key()throws Exception{
        if(key==null){
            String alias="pocsag_local_messages_v1";
            KeyStore store=KeyStore.getInstance("AndroidKeyStore");store.load(null);
            if(store.containsAlias(alias))key=(SecretKey)store.getKey(alias,null);
            else{
                KeyGenerator g=KeyGenerator.getInstance("AES","AndroidKeyStore");
                g.init(new KeyGenParameterSpec.Builder(alias,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
                    .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
                key=g.generateKey();
            }
        }
        return key;
    }
    private Cipher cipher(String pc,long id,int ric,byte[] encrypted)throws Exception{
        Cipher c=Cipher.getInstance("AES/GCM/NoPadding");
        if(encrypted==null)c.init(Cipher.ENCRYPT_MODE,key());
        else c.init(Cipher.DECRYPT_MODE,key(),new GCMParameterSpec(128,encrypted,0,12));
        c.updateAAD((pc+"|"+id+"|"+ric).getBytes(StandardCharsets.UTF_8));
        return c;
    }
    private byte[] seal(String pc,RemoteApi.Message m)throws Exception{
        Cipher c=cipher(pc,m.id,m.ric,null);
        byte[] plain=new JSONObject().put("timestamp",m.timestamp).put("frequency",m.frequency)
            .put("text",m.text).toString().getBytes(StandardCharsets.UTF_8);
        byte[] iv=c.getIV(),sealed=c.doFinal(plain),out=new byte[iv.length+sealed.length];
        System.arraycopy(iv,0,out,0,iv.length);
        System.arraycopy(sealed,0,out,iv.length,sealed.length);
        return out;
    }
    private static String[] args(String pc,long id){return new String[]{pc,Long.toString(id)};}
    private int insert(SQLiteDatabase db,String pc,Set<Integer> codes,List<RemoteApi.Message> page)throws Exception{
        int added=0;
        for(RemoteApi.Message m:page){
            if(!codes.contains(m.ric))continue;
            try(Cursor c=db.rawQuery("SELECT 1 FROM inbox WHERE pc=? AND id=?",args(pc,m.id))){
                if(c.moveToFirst())continue;
            }
            ContentValues v=new ContentValues();
            v.put("pc",pc);v.put("id",m.id);v.put("ric",m.ric);v.put("payload",seal(pc,m));
            db.insertOrThrow("inbox",null,v);added++;
        }
        return added;
    }
    synchronized int save(String pc,Set<Integer> codes,List<RemoteApi.Message> page)throws Exception{
        if(pc.isEmpty()||codes.isEmpty()||page.isEmpty())return 0;
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try{
            int count=insert(db,scope(pc),codes,page);
            db.setTransactionSuccessful();return count;
        }finally{db.endTransaction();}
    }

    // Only advance the contiguous interval after the corresponding rows are committed.
    static final class Range {
        final long high,low;
        Range(long high,long low){this.high=high;this.low=low;}
    }
    synchronized Range range(String pc,SortedSet<Integer> codes){
        try(Cursor c=getReadableDatabase().rawQuery("SELECT high,low FROM sync WHERE pc=? AND codes=?",
                new String[]{scope(pc),codes.toString()})){
            return c.moveToFirst()?new Range(c.getLong(0),c.getLong(1)):null;
        }
    }
    synchronized int merge(String host,SortedSet<Integer> codes,RemoteApi.Page page,Range old,boolean forward)throws Exception{
        String pc=scope(host);
        long high=old==null?0:old.high,low=old==null?0:old.low;
        if(!forward){
            low=page.more&&!page.messages.isEmpty()?page.messages.get(0).id:0;
            if(old!=null&&low!=0&&low>=old.low)throw new IllegalArgumentException("Curseur bloqué");
        }
        if(forward||old==null)high=Math.max(high,page.next);
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try{
            int count=insert(db,pc,codes,page.messages);
            db.execSQL("INSERT OR REPLACE INTO sync VALUES(?,?,?,?)",new Object[]{pc,codes.toString(),high,low});
            db.setTransactionSuccessful();return count;
        }finally{db.endTransaction();}
    }
    synchronized List<RemoteApi.Message> read(String host,Set<Integer> enabled,long before,int limit)throws Exception{
        List<RemoteApi.Message> rows=new ArrayList<>();
        if(enabled.isEmpty()||host.isEmpty())return rows;
        String pc=scope(host);
        StringBuilder ids=new StringBuilder();
        for(int ric:enabled){if(ids.length()>0)ids.append(',');ids.append(ric);}
        String sql="SELECT id,ric,payload FROM inbox WHERE pc=? AND payload IS NOT NULL AND ric IN ("+ids+")"
            +(before>0?" AND id<?":"")+" ORDER BY id DESC LIMIT "+limit;
        try(Cursor c=getReadableDatabase().rawQuery(sql,before>0?args(pc,before):new String[]{pc})){
            while(c.moveToNext()){
                long id=c.getLong(0);int ric=c.getInt(1);byte[] bytes=c.getBlob(2);
                Cipher cipher=cipher(pc,id,ric,bytes);
                String s=new String(cipher.doFinal(bytes,12,bytes.length-12),StandardCharsets.UTF_8);
                rows.add(new RemoteApi.Message(new JSONObject(s).put("id",Long.toString(id)).put("ric",ric)));
            }
        }
        return rows;
    }
    synchronized void remove(String host,Set<Long> ids){
        String pc=scope(host);
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try{
            if(ids==null)db.execSQL("UPDATE inbox SET payload=NULL,ric=NULL WHERE pc=? AND payload IS NOT NULL",new Object[]{pc});
            else for(long id:ids)db.execSQL("UPDATE inbox SET payload=NULL,ric=NULL WHERE pc=? AND id=?",new Object[]{pc,id});
            db.setTransactionSuccessful();
        }finally{db.endTransaction();}
    }
}
