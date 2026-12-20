package com.example.photoframe.home

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import java.io.IOException
import java.net.InetAddress
import java.net.Socket
import javax.net.SocketFactory
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

/**
 * Sends everything for the frame over the Wi-Fi. When the internet at home is down, Android
 * uses the mobile network for everything else, and the frame cannot be reached that way.
 */
class HomeNetwork(context: Context, private val changed: () -> Unit) : SocketFactory() {
    private val manager = context.getSystemService(ConnectivityManager::class.java)
    @Volatile private var wifi: Network? = null
    private val on = MutableStateFlow(false)

    /** Whether there is any way to the internet. It may still be a Wi-Fi that wants a login first. */
    val online: Boolean
        get() = manager.getNetworkCapabilities(manager.activeNetwork)?.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET) == true

    /** Whether this phone is on a Wi-Fi at all. */
    val onWifi: StateFlow<Boolean> = on.asStateFlow()

    fun watch() {
        // Internet is not asked for, so a Wi-Fi without it counts too.
        val request = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI).addTransportType(NetworkCapabilities.TRANSPORT_ETHERNET).build()
        manager.registerNetworkCallback(request, object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                wifi = network
                on.value = true
                changed()
            }

            override fun onLost(network: Network) {
                if (wifi == network) wifi = null
                on.value = wifi != null
                changed()
            }
        })
        // The mailbox takes any network, also the mobile one.
        manager.registerDefaultNetworkCallback(object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                if (network != wifi) changed()
            }
        })
    }

    override fun createSocket(): Socket = try {
        wifi?.socketFactory?.createSocket() ?: Socket()
    } catch (_: IOException) { // some VPN apps forbid choosing the network
        Socket()
    }

    // OkHttp only uses the one above.
    override fun createSocket(host: String, port: Int): Socket = throw UnsupportedOperationException()
    override fun createSocket(host: String, port: Int, local: InetAddress, localPort: Int): Socket = throw UnsupportedOperationException()
    override fun createSocket(host: InetAddress, port: Int): Socket = throw UnsupportedOperationException()
    override fun createSocket(host: InetAddress, port: Int, local: InetAddress, localPort: Int): Socket = throw UnsupportedOperationException()
}
