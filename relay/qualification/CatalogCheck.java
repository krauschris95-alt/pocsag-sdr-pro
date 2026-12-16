package org.pocsag.mobile;
import java.nio.file.*;
import org.json.*;
public class CatalogCheck {
 public static void main(String[] args)throws Exception{
  JSONObject o=new JSONArray(Files.readString(Path.of(args[0]))).getJSONObject(0);
  String key=Files.readString(Path.of(args[1])).trim(),tag=o.getString("tag_name"),body=o.getString("body");
  SignedUpdate update=new SignedUpdate(tag,body,key);
  try {new SignedUpdate(tag,"X"+body,key);throw new AssertionError();}
  catch(java.security.SignatureException expected){System.out.println("OK Android RSA and tamper rejection "+update.version);}
 }
}