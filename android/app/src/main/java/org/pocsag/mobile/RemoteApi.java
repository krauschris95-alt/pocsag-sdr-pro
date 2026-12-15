package org.pocsag.mobile;

import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.URI;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import javax.net.ssl.HttpsURLConnection;
import javax.crypto.SecretKeyFactory;
import javax.crypto.spec.PBEKeySpec;
import java.util.Locale;
import java.util.ArrayList;
import java.util.List;

final class RemoteApi {
    static final int MAX_BYTES = 4 * 1024 * 1024;
    static final String RELEASE_API = "https://api.github.com/repos/krauschris95-alt/pocsag-sdr-pro/releases?per_page=30";
    static URI endpoint(String raw) throws Exception {
        URI uri = URI.create(raw.trim());
        if (!"https".equalsIgnoreCase(uri.getScheme()) || uri.getHost()==null ||
                uri.getRawUserInfo()!=null || uri.getRawQuery()!=null || uri.getRawFragment()!=null ||
                (uri.getPath()!=null && !uri.getPath().isEmpty() && !"/".equals(uri.getPath())))
            throw new IllegalArgumentException("Adresse HTTPS personnelle requise (sans chemin).");
        return uri;
    }
    private static volatile String session = newSession();
    private static String newSession() {
        return java.util.UUID.randomUUID().toString().replace("-","")+java.util.UUID.randomUUID().toString().replace("-","");
    }
    static void reconnect(){ session=newSession(); }
    static String fetch(URL url, String key) throws Exception { return fetch(url,key,null); }
    private static String fetch(URL url, String key,String device) throws Exception {
        if (!"https".equals(url.getProtocol())) throw new SecurityException("HTTPS requis");
        HttpsURLConnection conn = (HttpsURLConnection)url.openConnection();
        conn.setInstanceFollowRedirects(false);
        conn.setConnectTimeout(6000); conn.setReadTimeout(15000);
        conn.setRequestProperty("Accept","application/json");
        conn.setRequestProperty("User-Agent","POCSAG-SDR-Mobile");
        if (device!=null) {
            conn.setRequestProperty("X-Pocsag-Session",device);
            conn.setRequestProperty("X-Pocsag-Platform","Android");
        }
        if (key!=null) {
            if (!key.matches("[0-9a-f]{64}")) throw new SecurityException("Clé personnelle invalide");
            conn.setRequestProperty("Authorization","Bearer "+key);
        }
        try {
            int code=conn.getResponseCode();
            if (code==401||code==403||code==429) throw new SecurityException("Accès refusé : vérifier le nom et le mot de passe");
            if (code!=200) throw new java.io.IOException("Serveur indisponible (HTTP "+code+")");
            try (InputStream input=conn.getInputStream(); ByteArrayOutputStream out=new ByteArrayOutputStream()) {
                byte[] buffer=new byte[8192]; int n;
                while((n=input.read(buffer))!=-1) {
                    if(out.size()+n>MAX_BYTES) throw new java.io.IOException("Page trop volumineuse");
                    out.write(buffer,0,n);
                }
                return out.toString(StandardCharsets.UTF_8.name());
            }
        } finally {conn.disconnect();}
    }
    static final class Message {
        final long id; final int ric; final long frequency; final String timestamp, text;
        Message(JSONObject obj) throws Exception {
            id=Long.parseLong(obj.getString("id")); ric=obj.getInt("ric");
            frequency=obj.getLong("frequency"); timestamp=obj.getString("timestamp"); text=obj.getString("text");
            if(id<=0||ric<0||ric>2097151||text.trim().isEmpty())throw new IllegalArgumentException("Message invalide");
        }
    }
    static final class Page {
        final List<Message> messages = new ArrayList<>();
        final long next; final boolean more;
        Page(String str) throws Exception {
            JSONObject obj=new JSONObject(str);
            if(obj.getInt("schema")!=1)throw new IllegalArgumentException("Version de serveur incompatible");
            next=Long.parseLong(obj.getString("next"));more=obj.getBoolean("more");
            JSONArray arr=obj.getJSONArray("messages");
            if(arr.length()>50||next<0)throw new IllegalArgumentException("Page invalide");
            long prev=0;for(int i=0;i<arr.length();i++){
                Message msg=new Message(arr.getJSONObject(i));
                if(msg.id<=prev)throw new IllegalArgumentException("Ordre de messages invalide");
                messages.add(msg);prev=msg.id;
            }
            if(prev!=0&&next!=prev)throw new IllegalArgumentException("Curseur incohérent");
        }
    }
    static boolean validName(String name){return name!=null&&name.matches("[A-Za-z0-9][A-Za-z0-9_-]{2,63}");}
    static boolean validCode(String code){return code!=null&&code.matches("[ -~]{12,128}")&&!code.trim().isEmpty();}
    static String derive(String code,String id) throws Exception {
        if(!validCode(code)||!id.matches("[0-9a-f]{64}"))throw new IllegalArgumentException("Nom ou code invalide");
        PBEKeySpec spec=new PBEKeySpec(code.toCharArray(),("POCSAG-Remote-v2:"+id).getBytes(StandardCharsets.UTF_8),600000,256);
        try {
            byte[] raw=SecretKeyFactory.getInstance("PBKDF2WithHmacSHA256").generateSecret(spec).getEncoded();
            StringBuilder hex=new StringBuilder(64);for(byte b:raw)hex.append(String.format(Locale.ROOT,"%02x",b&255));
            java.util.Arrays.fill(raw,(byte)0);return hex.toString();
        }finally{spec.clearPassword();}
    }
    static final class Access {
        final String id,key,device;
        Access(String id,String key){this.id=id;this.key=key;this.device=session;}
    }
    static Access resolve(String name,String code) throws Exception {
        if(!validName(name)||!validCode(code))throw new SecurityException("Nom du PC ou mot de passe invalide");
        URI base=endpoint(BuildConfig.RELAY_ORIGIN);
        JSONObject found=new JSONObject(fetch(base.resolve("/pocsag/v2/lookup?name="+name.toLowerCase(Locale.ROOT)).toURL(),null));
        String id=found.getString("id");if(!id.matches("[0-9a-f]{64}"))throw new IllegalArgumentException("Réponse du relais invalide");
        String key=derive(code,id);
        JSONObject status=new JSONObject(fetch(base.resolve("/pocsag/v2/"+id+"/status").toURL(),key));
        if(status.getInt("protocol")!=2)throw new IllegalArgumentException("Relais incompatible");
        return new Access(id,key);
    }
    static Page page(Access access,Long after,Long before) throws Exception {
        URI base=endpoint(BuildConfig.RELAY_ORIGIN);
        String query=after!=null?"?after="+after:before!=null?"?before="+before:"";
        return new Page(fetch(base.resolve("/pocsag/v2/"+access.id+"/messages"+query).toURL(),access.key,access.device));
    }
    static SignedUpdate findUpdate(String current) throws Exception {
        JSONArray releases=new JSONArray(fetch(new URL(RELEASE_API),null));
        String best=current;SignedUpdate update=null;boolean invalid=false;
        for(int i=0;i<releases.length();i++) {
            JSONObject r=releases.getJSONObject(i);String t=r.optString("tag_name");
            JSONObject author=r.optJSONObject("author");String publisher=author==null?"":author.optString("login");
            if(!publisher.equals("krauschris95-alt")||r.optBoolean("prerelease"))continue;
            if(r.optBoolean("draft")||!t.matches("mobile-v[0-9]{1,6}\\.[0-9]{1,6}\\.[0-9]{1,6}"))continue;
            String v=t.substring(8);
            if(compare(v,best)<=0)continue;
            JSONArray assets=r.optJSONArray("assets");if(assets==null)continue;
            for(int j=0;j<assets.length();j++)if(assets.getJSONObject(j).optString("name").equals("POCSAG-SDR-Mobile-"+v+".apk")){
                try{update=new SignedUpdate(t,r.optString("body"),BuildConfig.UPDATE_MODULUS);best=v;}
                catch(Exception badSignature){invalid=true;}
                break;
            }
        }
        if(invalid&&update==null)throw new java.security.SignatureException();return update;
    }
    static int compare(String a,String b) {
        String[] x=a.split("\\."),y=b.split("\\.");
        for(int i=0;i<3;i++){int cmp=Integer.compare(Integer.parseInt(x[i]),Integer.parseInt(y[i]));if(cmp!=0)return cmp;}
        return 0;
    }
}
