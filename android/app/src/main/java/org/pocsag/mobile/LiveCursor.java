package org.pocsag.mobile;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** A successful snapshot establishes the boundary. Only forward pages can be delivered. */
final class LiveCursor {
    private Long last;
    private long epoch;
    private long previous;
    static final class Request {
        final long epoch;
        final Long after;
        Request(long epoch,Long after){this.epoch=epoch;this.after=after;}
    }
    synchronized void reset(){epoch++;last=null;previous=0;}
    synchronized Request begin(long elapsed){
        // A suspended poller must not replay hours of traffic on wake.
        if(previous!=0 && elapsed-previous>15000)reset();
        return new Request(epoch,last);
    }
    synchronized boolean current(Request request){return request.epoch==epoch;}
    synchronized List<RemoteApi.Message> accept(Request request,RemoteApi.Page page,long elapsed){
        if(!current(request))return Collections.emptyList();
        previous=elapsed;
        if(request.after==null){
            last=page.next;
            return Collections.emptyList();
        }
        List<RemoteApi.Message> fresh=new ArrayList<>();
        for(RemoteApi.Message m:page.messages)if(m.id>last){fresh.add(m);last=m.id;}
        return fresh;
    }
}
