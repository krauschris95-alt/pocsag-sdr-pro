package org.pocsag.mobile;

import org.junit.Test;
import org.json.JSONArray;
import org.json.JSONObject;
import static org.junit.Assert.*;

public class RemoteApiTest {
    private JSONObject row(String id, int ric, String text) throws Exception {
        return new JSONObject().put("id",id).put("ric",ric).put("frequency",169626000)
                .put("timestamp","2026-01-01T10:00:00+01:00").put("text",text);
    }
    private String page(JSONArray rows, String next) throws Exception {
        return new JSONObject().put("schema",1).put("messages",rows).put("next",next).put("more",false).toString();
    }
    @Test public void multilineMessageNotTruncated() throws Exception {
        String complete="DEMONSTRATION\n"+"x".repeat(3000)+"\nFIN";
        RemoteApi.Page p=new RemoteApi.Page(page(new JSONArray().put(row("7",11,complete)),"7"));
        assertEquals(complete,p.messages.get(0).text);
        assertEquals(7,p.next);
    }
    @Test(expected=IllegalArgumentException.class) public void rejectsDuplicateMessageIds() throws Exception {
        new RemoteApi.Page(page(new JSONArray().put(row("7",11,"DEMO")).put(row("7",22,"DEMO")),"7"));
    }
    @Test(expected=IllegalArgumentException.class) public void rejectsWrongCursor() throws Exception {
        new RemoteApi.Page(page(new JSONArray().put(row("7",11,"DEMO")),"8"));
    }
    @Test public void tlsEndpointValidation() throws Exception {
        assertEquals("example.invalid",RemoteApi.endpoint("https://example.invalid").getHost());
        for(String bad:new String[]{"http://example.invalid","https://user@example.invalid","https://example.invalid/?token=test","https://example.invalid/other","https://example.invalid/#key"}){
            try { RemoteApi.endpoint(bad);fail("Accepted "+bad); }catch(IllegalArgumentException expected){}
        }
    }
    @Test public void samePersonalCodeProtocol() throws Exception {
        String id="a".repeat(64);
        assertTrue(RemoteApi.validName("PC-DEMO"));assertFalse(RemoteApi.validName("PC DEMO"));
        assertTrue(RemoteApi.validCode("synthetic-code-2026"));assertFalse(RemoteApi.validCode("1234"));
        assertEquals("2d8a7c1c0708b9627cd055923d43b2526120bf5c40facdebb79ac110e3fd73a4",RemoteApi.derive("synthetic-code-2026",id));
        assertNotEquals(RemoteApi.derive("synthetic-code-2026",id),RemoteApi.derive("synthetic-code-2027",id));
    }
    @Test public void numericReleaseComparison() {
        assertTrue(RemoteApi.compare("0.1.10","0.1.9")>0);
        assertEquals(0,RemoteApi.compare("0.1.0","0.1.0"));
        assertTrue(RemoteApi.compare("0.0.99","0.1.0")<0);
    }
}
