package com.mtp8350.usbdual;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Intent;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.HashMap;
import java.util.Map;

/**
 * Keeps a status-bar entry for the dual-USB configuration and refreshes it
 * from the same kernel state that the activity renders.
 */
public class UsbDualService extends Service {
    private static final String CHANNEL_ID = "usb_dual_status";
    private static final int NOTIFICATION_ID = 8350;
    private static final String SCRIPT = "/data/adb/mtp-usb-dual.sh";
    private static final String[] SU_CANDIDATES = {
            "/system/xbin/su", "/system/bin/su", "su"
    };

    private final Handler handler = new Handler(Looper.getMainLooper());
    private String summary = "USB 双口状态读取中";

    private final Runnable refresh = new Runnable() {
        @Override
        public void run() {
            new Thread(new Runnable() {
                @Override
                public void run() {
                    final String output = execRoot(SCRIPT + " status");
                    handler.post(new Runnable() {
                        @Override
                        public void run() {
                            updateSummary(output);
                            postNotification();
                            // At boot the USB gadget is attached well after
                            // BOOT_COMPLETED.  Retry quickly until the status
                            // command returns real values, then refresh at a
                            // low rate so the notification follows hot-plug
                            // and function changes without waking the CPU.
                            boolean ready = output.contains("usb0_role=");
                            handler.postDelayed(refresh, ready ? 15000 : 4000);
                        }
                    });
                }
            }).start();
        }
    };

    @Override
    public void onCreate() {
        super.onCreate();
        createChannel();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        startForeground(NOTIFICATION_ID, buildNotification());
        handler.removeCallbacks(refresh);
        handler.post(refresh);
        return START_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onDestroy() {
        handler.removeCallbacks(refresh);
        super.onDestroy();
    }

    private void updateSummary(String output) {
        Map<String, String> values = new HashMap<>();
        for (String line : output.split("\n")) {
            int eq = line.indexOf('=');
            if (eq > 0) {
                String key = line.substring(0, eq).trim();
                if (key.matches("[a-z0-9_]+")) {
                    values.put(key, line.substring(eq + 1).trim());
                }
            }
        }
        String role0 = values.get("usb0_role");
        String role1 = values.get("usb1_role");
        String config = values.get("usb_config");
        String devicePort = values.get("device_port");
        if ("usb0".equals(devicePort)) {
            summary = "被控端口 USB0（" + readableConfig(config) + "）   USB1：主机";
        } else if ("usb1".equals(devicePort)) {
            summary = "USB0：主机   被控端口 USB1（" + readableConfig(config) + "）";
        } else {
            summary = "USB0：主机   USB1：主机（当前无被控端口）";
        }
    }

    private String readableConfig(String config) {
        if (config == null) {
            return "未知";
        }
        if (config.contains("mtp") && config.contains("diag") && config.contains("adb")) {
            return "MTP/ADB/Diag";
        }
        if (config.contains("ptp")) {
            return "PTP/ADB";
        }
        if (config.contains("midi")) {
            return "MIDI/ADB";
        }
        if (config.contains("rndis")) {
            return "USB 网络共享";
        }
        if (config.contains("adb")) {
            return "仅 ADB";
        }
        return "未连接";
    }

    private void createChannel() {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID, "USB 双口状态", NotificationManager.IMPORTANCE_LOW);
        channel.setDescription("显示 USB0/USB1 当前角色与连接模式");
        nm.createNotificationChannel(channel);
    }

    private Notification buildNotification() {
        PendingIntent pending = PendingIntent.getActivity(
                this, 0, new Intent(this, MainActivity.class),
                PendingIntent.FLAG_UPDATE_CURRENT);
        return new Notification.Builder(this, CHANNEL_ID)
                .setSmallIcon(android.R.drawable.stat_notify_sync)
                .setContentTitle("USB 双口设置")
                .setContentText(summary)
                .setStyle(new Notification.BigTextStyle().bigText(summary))
                .setContentIntent(pending)
                .setOngoing(true)
                .build();
    }

    private void postNotification() {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        nm.notify(NOTIFICATION_ID, buildNotification());
    }

    private String execRoot(String command) {
        StringBuilder output = new StringBuilder();
        try {
            Process process = null;
            for (String su : SU_CANDIDATES) {
                try {
                    ProcessBuilder builder = new ProcessBuilder(su, "-c", command);
                    builder.redirectErrorStream(true);
                    process = builder.start();
                    break;
                } catch (Exception ignored) {
                }
            }
            if (process == null) {
                return "error=no-su\n";
            }
            BufferedReader reader = new BufferedReader(
                    new InputStreamReader(process.getInputStream()));
            String line;
            while ((line = reader.readLine()) != null) {
                output.append(line).append('\n');
            }
            process.waitFor();
        } catch (Exception e) {
            output.append("error=").append(e.getClass().getSimpleName()).append('\n');
        }
        return output.toString();
    }
}
