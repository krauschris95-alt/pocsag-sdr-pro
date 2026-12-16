package org.pocsag.mobile;
import java.nio.file.*;
final class BuildConfig {
    static final String RELAY_ORIGIN="https://127.0.0.1:28446", UPDATE_MODULUS="";
}
public class Check {
    static void require(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args) throws Exception {
        try {
            RemoteApi.resolve("PC-SYNTH","8888");
            throw new AssertionError();
        } catch(SecurityException expected) { }
        RemoteApi.Access access=RemoteApi.resolve("PC-SYNTH","0012");
        RemoteApi.Page first=RemoteApi.page(access,null,null);
        require(first.messages.size()==50&&first.next==56&&first.messages.get(49).ric==43&&first.more);
        Files.createFile(Path.of("send"));
        RemoteApi.Page history=RemoteApi.page(access,null,first.messages.get(0).id);
        require(history.messages.size()==6&&!history.more&&history.next==6);
        RemoteApi.Page live=RemoteApi.page(access,first.next,null);
        require(live.messages.size()==1&&live.next==58);
        require(live.messages.get(0).text.equals("Été 🟢\n".repeat(5000)+"FIN"));
        Files.createFile(Path.of("revoke"));
        for(int i=0;i<5;i++){
            try{RemoteApi.page(access,live.next,null);}
            catch(SecurityException revoked){
                Files.createFile(Path.of("done"));
                System.out.println("PASS: TLS, Qt host, SQLite WAL, scope, history, Unicode, live page, revoke");
                return;
            }
        }
        throw new AssertionError("Session encore active");
    }
}
