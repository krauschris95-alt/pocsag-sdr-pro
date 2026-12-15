package org.pocsag.mobile;

import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.URI;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import javax.net.ssl.HttpsURLConnection;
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
    static String fetch(URL url, String key) throws Exception {
        if (!"https".equals(url.getProtocol())) throw new SecurityException("HTTPS requis");
        HttpsURLConnection conn = (HttpsURLConnection)url.openConnection();
        conn.setInstanceFollowRedirects(false);
        conn.setConnectTimeout(6000); conn.setReadTimeout(7000);
        conn.setRequestProperty("Accept","application/json");
        conn.setRequestProperty("User-Agent","POCSAG-SDR-Mobile");
        if (key!=null) {
            if (!key.matches("[0-9a-f]{64}")) throw new SecurityException("Clé personnelle invalide");
            conn.setRequestProperty("Authorization","Bearer "+key);
        }
        try {
            int code=conn.getResponseCode();
            if (code==401||code==403) throw new SecurityException("Accès refusé : vérifier la clé personnelle");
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
    static Page page(String host,String key,Long after,Long before) throws Exception {
        URI base=endpoint(host);
        String query=after!=null?"?after="+after:before!=null?"?before="+before:"";
        return new Page(fetch(base.resolve("/pocsag/v1/messages"+query).toURL(),key));
    }
    static String findUpdate(String current) throws Exception {
        JSONArray releases=new JSONArray(fetch(new URL(RELEASE_API),null));
        String best=current, tag=null;
        for(int i=0;i<releases.length();i++) {
            JSONObject r=releases.getJSONObject(i);String t=r.optString("tag_name");
            if(r.optBoolean("draft")||!t.matches("mobile-v[0-9]{1,6}\\.[0-9]{1,6}\\.[0-9]{1,6}"))continue;
            String v=t.substring(8);
            if(compare(v,best)<=0)continue;
            JSONArray assets=r.optJSONArray("assets");if(assets==null)continue;
            for(int j=0;j<assets.length();j++)if(assets.getJSONObject(j).optString("name").equals("POCSAG-SDR-Mobile-"+v+".apk")){
                best=v;tag=t;break;
            }
        }
        return tag;
    }
    static int compare(String a,String b) {
        String[] x=a.split("\\."),y=b.split("\\.");
        for(int i=0;i<3;i++){int cmp=Integer.compare(Integer.parseInt(x[i]),Integer.parseInt(y[i]));if(cmp!=0)return cmp;}
        return 0;
    }
}
