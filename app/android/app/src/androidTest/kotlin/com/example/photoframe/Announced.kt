package com.example.photoframe

import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import com.example.photoframe.home.FrameFinder
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.suspendCancellableCoroutine

/** A frame that the phone calls out itself, because an emulator cannot hear the computer. */
class Announced(id: String, name: String, port: Int = 8099) : AutoCloseable {
    private val manager = phone.getSystemService(NsdManager::class.java)
    private lateinit var listener: NsdManager.RegistrationListener

    init {
        val service = NsdServiceInfo().apply {
            serviceName = name
            serviceType = FrameFinder.KIND
            this.port = port
            setAttribute("id", id)
            setAttribute("name", name)
            setAttribute("api", "1")
        }
        runBlocking {
            suspendCancellableCoroutine { c ->
                listener = object : NsdManager.RegistrationListener {
                    override fun onServiceRegistered(info: NsdServiceInfo) = c.resume(Unit)
                    override fun onRegistrationFailed(info: NsdServiceInfo, error: Int) = c.resumeWithException(IllegalStateException("$error"))
                    override fun onServiceUnregistered(info: NsdServiceInfo) = Unit
                    override fun onUnregistrationFailed(info: NsdServiceInfo, error: Int) = Unit
                }
                manager.registerService(service, NsdManager.PROTOCOL_DNS_SD, listener)
            }
        }
    }

    override fun close() = manager.unregisterService(listener)
}
