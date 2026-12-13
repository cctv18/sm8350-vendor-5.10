package com.mtp8350.usbdual;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** Starts the dual-USB status service once the framework has booted. */
public class BootReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        if (!Intent.ACTION_BOOT_COMPLETED.equals(intent.getAction())) {
            return;
        }
        try {
            context.startForegroundService(new Intent(context, UsbDualService.class));
        } catch (Exception ignored) {
        }
    }
}
