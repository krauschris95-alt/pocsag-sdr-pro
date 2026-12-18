package org.pocsag.mobile;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;

/** Invalidate pending responses even if a link drops and returns between two polls. */
final class LiveNetwork extends ConnectivityManager.NetworkCallback {
    private final ConnectivityManager manager;
    private final LiveCursor cursor;
    private Network network;
    private boolean validated;
    LiveNetwork(Context context,LiveCursor cursor){
        this.cursor=cursor;
        manager=context.getSystemService(ConnectivityManager.class);
        network=manager.getActiveNetwork();
        manager.registerDefaultNetworkCallback(this);
    }
    @Override public void onAvailable(Network n){
        if(!n.equals(network)){network=n;validated=false;cursor.reset();}
    }
    @Override public void onLost(Network n){
        if(n.equals(network)){network=null;validated=false;cursor.reset();}
    }
    @Override public void onCapabilitiesChanged(Network n,NetworkCapabilities caps){
        if(!n.equals(network))return;
        boolean online=caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_VALIDATED);
        if(validated&&!online)cursor.reset();
        validated=online;
    }
    void close(){manager.unregisterNetworkCallback(this);}
}
