package com.example.mikrofon

import android.Manifest
import android.content.Intent
import android.os.Bundle
import android.widget.Button
import android.widget.EditText
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import java.net.DatagramSocket
import java.net.InetAddress
import kotlin.concurrent.thread

class MainActivity : AppCompatActivity() {

    private lateinit var tvMyIp: TextView
    private lateinit var tvStatus: TextView
    private lateinit var btnStart: Button
    private lateinit var btnStop: Button //future stop button
    private lateinit var etPort: EditText

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        tvMyIp = findViewById(R.id.tvMyIp)
        tvStatus = findViewById(R.id.tvStatus)
        btnStart = findViewById(R.id.Start)
        etPort = findViewById(R.id.etPort)

        // android perms
        ActivityCompat.requestPermissions(this, arrayOf(Manifest.permission.RECORD_AUDIO, Manifest.permission.FOREGROUND_SERVICE), 1)

        //IP
        thread {
            val ip = getLocalIpAddress()
            runOnUiThread { tvMyIp.text = ip }
        }

        btnStart.setOnClickListener {
            //start animation
            btnStart.animate().alpha(0.5f).setDuration(100).withEndAction {
                btnStart.animate().alpha(1.0f).duration = 100
            }

            val port = getPortSafe()
            startServiceFunc(port)
            tvStatus.text = "Status: Waiting for connection (Port $port)"
        }
    }

    private fun startServiceFunc(port: Int) {
        val serviceIntent = Intent(this, AudioService::class.java)
        serviceIntent.putExtra("PORT", port)

        // service
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.O) {
            startForegroundService(serviceIntent)
        } else {
            startService(serviceIntent)
        }
    }

    //future stop button
    private fun stopServiceFunc() {
        val serviceIntent = Intent(this, AudioService::class.java)
        serviceIntent.action = "STOP"
        startService(serviceIntent)
        tvStatus.text = "Status: Stop"
    }

    private fun getPortSafe(): Int {
        val text = etPort.text.toString()
        return if (text.isNotEmpty()) {
            try { text.toInt() } catch (e: Exception) { 12345 }
        } else { 12345 }
    }

    private fun getLocalIpAddress(): String {
        return try {
            val socket = DatagramSocket()
            socket.connect(InetAddress.getByName("8.8.8.8"), 10002)
            val ip = socket.localAddress.hostAddress
            socket.close()
            ip ?: "error - IP"
        } catch (ex: Exception) { "error: ${ex.message}" }
    }
}