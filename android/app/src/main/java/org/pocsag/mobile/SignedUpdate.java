package org.pocsag.mobile;

import java.io.*;
import java.net.*;
import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.security.spec.RSAPublicKeySpec;
import java.util.Base64;
import javax.net.ssl.HttpsURLConnection;

final class SignedUpdate {
    final String version, file, tag, notes;
    private final String hash;

    SignedUpdate(String tag,String body,String modulus) throws Exception {
        this.tag=tag;
        version=tag.substring(8);
        file="POCSAG-SDR-Mobile-"+version+".apk";
        String lines=body.replace("\r\n","\n").trim();
        int split=lines.lastIndexOf('\n');
        if(split<=0)throw new SignatureException();
        notes=lines.substring(0,split).trim();
        String[] parts=lines.substring(split+1).split(" ");
        if(parts.length!=3||!parts[0].equals("POCSAG1")||!parts[1].matches("[a-f0-9]{64}"))
            throw new SignatureException();
        hash=parts[1];
        byte[] n=Base64.getUrlDecoder().decode(modulus);
        if(n.length!=384)throw new SignatureException();
        Signature verifier=Signature.getInstance("SHA256withRSA");
        verifier.initVerify(KeyFactory.getInstance("RSA").generatePublic(
            new RSAPublicKeySpec(new BigInteger(1,n),BigInteger.valueOf(65537))));
        verifier.update(("POCSAG1\n"+tag+"\n"+file+"\n"+hash+"\n"+notes).getBytes(StandardCharsets.UTF_8));
        if(!verifier.verify(Base64.getUrlDecoder().decode(parts[2])))throw new SignatureException();
    }

    File download(File cache) throws Exception {
        File dir=new File(cache,"verified");
        if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException();
        URL url=new URL("https://github.com/krauschris95-alt/pocsag-sdr-pro/releases/download/"+tag+"/"+file);
        for(int i=0;i<5;i++){
            if(!url.getProtocol().equals("https")||url.getUserInfo()!=null||
                (url.getPort()!=-1&&url.getPort()!=443)||
                !(url.getHost().equals("github.com")||url.getHost().endsWith(".githubusercontent.com")))
                throw new SecurityException();
            HttpsURLConnection c=(HttpsURLConnection)url.openConnection();
            c.setInstanceFollowRedirects(false);
            c.setConnectTimeout(8000);c.setReadTimeout(15000);
            try{
                int code=c.getResponseCode();
                if(code>=300&&code<400){url=new URL(url,c.getHeaderField("Location"));continue;}
                if(code!=200)throw new IOException();
                File out=File.createTempFile("update-",".part",dir);
                try {
                    MessageDigest sha=MessageDigest.getInstance("SHA-256");
                    try(InputStream in=c.getInputStream();FileOutputStream stream=new FileOutputStream(out)){
                        byte[] block=new byte[32768];long total=0;int count;
                        while((count=in.read(block))!=-1){
                            if((total+=count)>128L*1024*1024||Thread.currentThread().isInterrupted())throw new IOException();
                            sha.update(block,0,count);stream.write(block,0,count);
                        }
                    }
                    if(!new BigInteger(1,sha.digest()).equals(new BigInteger(hash,16)))throw new SignatureException();
                    File apk=new File(dir,out.getName()+".apk");
                    if(!out.renameTo(apk))throw new IOException();
                    return apk;
                } finally { if(out.exists())out.delete(); }
            }finally{c.disconnect();}
        }
        throw new IOException();
    }
}
