package org.pocsag.mobile;
import java.nio.file.*;
import java.util.*;
public class Reader {
 static long now(){return System.currentTimeMillis();}
 public static void main(String[] args)throws Exception{
  var in=new java.io.BufferedReader(new java.io.InputStreamReader(System.in));
  String name=in.readLine(),key=in.readLine();
  long t=now();
  RemoteApi.Access access=RemoteApi.resolve(name,key);
  System.out.println("auth_ms="+(now()-t)+" headOnly="+access.headOnly);
  LiveCursor live=new LiveCursor();
  var initial=live.begin(now());
  var page=RemoteApi.page(access,null,null);
  if(!live.accept(initial,page,now()).isEmpty()||page.next!=1||page.lastFrequency!=100000000)throw new AssertionError();
  System.out.println("baseline_ms="+(now()-t));
  var check=live.begin(now());
  if(!live.accept(check,RemoteApi.page(access,check.after,null),now()).isEmpty())throw new AssertionError();
  System.out.println("ready_ms="+(now()-t));
  for(int i=1;i<=5;i++){
   var proc=new ProcessBuilder("python.exe","-B","-I","emit.py",Integer.toString(i)).redirectError(ProcessBuilder.Redirect.INHERIT).start();
   String line=new String(proc.getInputStream().readAllBytes()).trim();
   if(proc.waitFor()!=0)throw new AssertionError();
   long commit=Long.parseLong(line);
   List<RemoteApi.Message> result;
   do {
    Thread.sleep(300);
    var req=live.begin(now());
    result=live.accept(req,RemoteApi.page(access,req.after,null),now());
    if(now()-commit>6000)throw new AssertionError("late");
   }while(result.isEmpty());
   long received=now();
   if(result.size()!=1||result.get(0).id!=i+2||!result.get(0).text.equals("LAB-"+i+"-"+"x".repeat(12000)+"-FIN"))throw new AssertionError();
   System.out.println("windows_commit="+commit+" java_received="+received+" delay_ms="+(received-commit));
  }
 }
}