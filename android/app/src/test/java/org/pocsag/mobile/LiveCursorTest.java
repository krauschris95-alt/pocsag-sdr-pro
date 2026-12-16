package org.pocsag.mobile;
import org.junit.Test;
import org.json.*;
import static org.junit.Assert.*;

public class LiveCursorTest {
    private RemoteApi.Page page(int first,int last,boolean more)throws Exception{
        JSONArray a=new JSONArray();
        for(int i=first;i<=last;i++)a.put(new JSONObject().put("id",""+i)
            .put("ric",123).put("timestamp","2026-01-01T10:00:00Z")
            .put("frequency",169625000).put("text","test "+i));
        return new RemoteApi.Page(new JSONObject().put("schema",1).put("next",""+last)
                .put("messages",a).put("more",more).toString());
    }
    @Test public void initialSnapshotAndReconnectAreSilent()throws Exception{
        LiveCursor live=new LiveCursor();
        assertTrue(live.accept(live.begin(1),page(1,50,true),2).isEmpty());
        assertEquals(50L,live.begin(3).after.longValue());
        assertEquals(1,live.accept(live.begin(4),page(50,51,false),5).size());
        var pending=live.begin(6);
        live.reset();
        assertTrue(live.accept(pending,page(52,70,false),7).isEmpty());
        assertNull(live.begin(8).after);
        assertTrue(live.accept(live.begin(9),page(400,449,true),10).isEmpty());
        assertEquals(450,live.accept(live.begin(11),page(449,450,false),12).get(0).id);
        assertTrue(live.accept(live.begin(13),page(449,450,false),14).isEmpty());
    }
    @Test public void wakeAndEmptySource()throws Exception{
        LiveCursor live=new LiveCursor();
        assertTrue(live.accept(live.begin(1),page(1,0,false),2).isEmpty());
        assertEquals(50,live.accept(live.begin(3),page(1,50,true),4).size());
        assertEquals(2,live.accept(live.begin(5),page(51,52,false),6).size());
        assertNull(live.begin(60000).after);
        assertTrue(live.accept(live.begin(60001),page(500,549,true),60002).isEmpty());
    }
}
