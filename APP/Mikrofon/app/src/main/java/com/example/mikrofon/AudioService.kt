package com.example.mikrofon

import android.Manifest
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Intent
import android.content.pm.PackageManager
import android.media.AudioFormat
import android.media.AudioRecord
import android.media.MediaRecorder
import android.os.Build
import android.os.IBinder
import android.util.Log
import androidx.core.app.ActivityCompat
import androidx.core.app.NotificationCompat
import java.net.DatagramPacket
import java.net.DatagramSocket
import kotlin.concurrent.thread

class AudioService : Service() {

    private val CHANNEL_ID = "MicServiceChannel"
    private var isRunning = false
    private var serverSocket: DatagramSocket? = null
    private var recorder: AudioRecord? = null

    //Audio
    private val SAMPLE_RATE = 44100
    private val CHANNEL_CONFIG = AudioFormat.CHANNEL_IN_MONO
    private val AUDIO_FORMAT = AudioFormat.ENCODING_PCM_16BIT

    override fun onCreate() {
        super.onCreate()
        createNotificationChannel()
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val action = intent?.action

        if (action == "STOP") {
            stopSelf()
            return START_NOT_STICKY
        }

        val port = intent?.getIntExtra("PORT", 12345) ?: 12345

        //notification for background running
        val notification = createNotification()

        startForeground(1, notification)

        if (isRunning) {
            stopStreaming()
        }

        startStreaming(port)

        return START_NOT_STICKY
    }

    private fun startStreaming(port: Int) {
        isRunning = true
        thread {
            try {
                Log.d("AudioService", "Running on port: $port")
                serverSocket = DatagramSocket(port)

                //lapa
                val handshakeBuffer = ByteArray(1024)
                val handshakePacket = DatagramPacket(handshakeBuffer, handshakeBuffer.size)

                serverSocket!!.receive(handshakePacket)

                val pcAddress = handshakePacket.address
                val pcPort = handshakePacket.port
                Log.d("AudioService", "Connected to: ${pcAddress.hostAddress}")

                //audio
                if (ActivityCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
                    Log.e("AudioService", "Error: missing permission!")
                    stopSelf()
                    return@thread
                }

                val minBufSize = AudioRecord.getMinBufferSize(SAMPLE_RATE, CHANNEL_CONFIG, AUDIO_FORMAT)
                val buffer = ByteArray(minBufSize)

                recorder = AudioRecord(
                    MediaRecorder.AudioSource.MIC,
                    SAMPLE_RATE,
                    CHANNEL_CONFIG,
                    AUDIO_FORMAT,
                    minBufSize
                )
                recorder?.startRecording()

                //main
                while (isRunning) {
                    val bytesRead = recorder?.read(buffer, 0, buffer.size) ?: -1
                    if (bytesRead > 0) {
                        val packet = DatagramPacket(buffer, bytesRead, pcAddress, pcPort)
                        serverSocket?.send(packet)
                    } else if (bytesRead < 0) {
                        break
                    }
                }
            } catch (e: Exception) {
                Log.e("AudioService", "Error: ${e.message}")
            } finally {
                stopStreaming()
            }
        }
    }

    private fun stopStreaming() {
        isRunning = false
        try {
            serverSocket?.close()
            recorder?.stop()
            recorder?.release()
        } catch (e: Exception) { e.printStackTrace() }
    }

    override fun onDestroy() {
        super.onDestroy()
        stopStreaming()
    }

    override fun onBind(intent: Intent?): IBinder? {
        return null
    }

    //notification
    private fun createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val serviceChannel = NotificationChannel(
                CHANNEL_ID,
                "microphone ch",
                NotificationManager.IMPORTANCE_LOW
            )
            val manager = getSystemService(NotificationManager::class.java)
            manager.createNotificationChannel(serviceChannel)
        }
    }

    private fun createNotification(): Notification {
        //main
        val notificationIntent = Intent(this, MainActivity::class.java)
        val pendingIntent = PendingIntent.getActivity(
            this, 0, notificationIntent, PendingIntent.FLAG_IMMUTABLE
        )

        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setContentTitle("App is working...")
            .setContentText("Audio transmission is on")
            .setSmallIcon(android.R.drawable.ic_btn_speak_now)
            .setContentIntent(pendingIntent)
            .build()
    }
}