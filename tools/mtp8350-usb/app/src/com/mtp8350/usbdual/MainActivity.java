package com.mtp8350.usbdual;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.HashMap;
import java.util.Map;

/**
 * Per-port host/device role and port-0 composition selection for the
 * MTP8350 dual-USB engineering board.
 *
 * The activity is a thin client over mtp-usb-dual.sh, which owns every
 * kernel and init operation. The UI only renders state read back from
 * the kernel, so a role rejected by the PMIC PPM is reported as a
 * failure instead of a fake success. The original framework USB
 * preferences, including USB tethering, stay reachable from the system
 * entry points offered at the bottom of the screen.
 */
public class MainActivity extends Activity {
    private static final String SCRIPT = "/data/adb/mtp-usb-dual.sh";
    private static final String[] SU_CANDIDATES = {
            "/system/xbin/su", "/system/bin/su", "su"
    };
    private static final String CHANNEL_ID = "usb_dual_status";
    private static final int NOTIFICATION_ID = 8350;

    private static final int ID_USB0_DEVICE = 1001;
    private static final int ID_USB0_HOST = 1002;
    private static final int ID_USB1_HOST = 2001;
    private static final int ID_USB1_DEVICE = 2002;

    private final Handler ui = new Handler(Looper.getMainLooper());
    private final String[] funcLabels = {
            "MTP 文件传输（保留 ADB/Diag）",
            "PTP 相机（保留 ADB）",
            "MIDI（保留 ADB）",
            "USB 网络共享（RNDIS）",
            "不传输（仅 ADB）"
    };
    private final String[] funcKeys = {"mtp", "ptp", "midi", "tether", "none"};

    private TextView summaryView;
    private TextView detailView;
    private RadioGroup usb0Group;
    private RadioGroup usb1Group;
    private Spinner funcSpinner;
    private boolean refreshing;
    private boolean uiReady;
    private int lastRoleGroup;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        createNotificationChannel();
        setContentView(buildUi());
        refreshStatus();
    }

    @Override
    protected void onResume() {
        super.onResume();
        try {
            startForegroundService(new Intent(this, UsbDualService.class));
        } catch (Exception ignored) {
        }
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private View buildUi() {
        ScrollView scroll = new ScrollView(this);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(18);
        root.setPadding(pad, pad, pad, pad);
        scroll.addView(root);

        TextView title = new TextView(this);
        title.setText("USB 双口独立设置");
        title.setTextSize(24);
        title.setTextColor(Color.BLACK);
        root.addView(title);

        TextView note = new TextView(this);
        note.setText("端口 0：调试 Type-C，默认连接电脑（MTP/ADB/Diag）。\n"
                + "端口 1：OTG Type-C，默认主机，可接 U 盘。\n"
                + "5 项连接模式作用于当前处于被控（device）的端口；同一时间"
                + "只允许一个端口被控，选择后立即生效。\n"
                + "注意：把端口 0 设为主机会断开本机 ADB，需要 UART 才能切回。");
        note.setTextSize(13);
        note.setTextColor(Color.DKGRAY);
        LinearLayout.LayoutParams noteLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        noteLp.topMargin = dp(8);
        noteLp.bottomMargin = dp(10);
        root.addView(note, noteLp);

        summaryView = new TextView(this);
        summaryView.setTextSize(15);
        summaryView.setTypeface(Typeface.DEFAULT_BOLD);
        summaryView.setTextColor(Color.rgb(0x11, 0x5E, 0x2B));
        summaryView.setText("USB 双口状态读取中");
        root.addView(summaryView, matchWrap());

        detailView = new TextView(this);
        detailView.setTextSize(12);
        detailView.setTypeface(Typeface.MONOSPACE);
        detailView.setTextColor(Color.DKGRAY);
        root.addView(detailView, matchWrap());

        root.addView(section("端口 0（USB0 / a600000.dwc3）"));
        usb0Group = new RadioGroup(this);
        usb0Group.setOrientation(RadioGroup.HORIZONTAL);
        addRole(usb0Group, ID_USB0_DEVICE, "设备（连接电脑）");
        addRole(usb0Group, ID_USB0_HOST, "主机（接外设）");
        root.addView(usb0Group, matchWrap());

        root.addView(label("被控端口连接模式（5 项）"));
        funcSpinner = new Spinner(this);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(
                this, android.R.layout.simple_spinner_item, funcLabels);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        funcSpinner.setAdapter(adapter);
        root.addView(funcSpinner, matchWrap());

        root.addView(section("端口 1（USB1 / a800000.dwc3）"));
        usb1Group = new RadioGroup(this);
        usb1Group.setOrientation(RadioGroup.HORIZONTAL);
        addRole(usb1Group, ID_USB1_DEVICE, "设备（连接电脑）");
        addRole(usb1Group, ID_USB1_HOST, "主机（接外设）");
        root.addView(usb1Group, matchWrap());

        LinearLayout buttons = new LinearLayout(this);
        buttons.setOrientation(LinearLayout.HORIZONTAL);
        buttons.setGravity(Gravity.CENTER_VERTICAL);
        Button refresh = makeButton("刷新");
        buttons.addView(refresh);
        LinearLayout.LayoutParams buttonsLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        buttonsLp.topMargin = dp(12);
        root.addView(buttons, buttonsLp);

        TextView systemNote = new TextView(this);
        systemNote.setText("端口角色与连接模式在点击后立即写入内核，并保存为"
                + "下次开机使用的组合。");
        systemNote.setTextSize(12);
        systemNote.setTextColor(Color.GRAY);
        root.addView(systemNote, matchWrap());

        usb0Group.setOnCheckedChangeListener(new RadioGroup.OnCheckedChangeListener() {
            @Override
            public void onCheckedChanged(RadioGroup group, int checkedId) {
                lastRoleGroup = 0;
                onRoleChanged();
            }
        });
        usb1Group.setOnCheckedChangeListener(new RadioGroup.OnCheckedChangeListener() {
            @Override
            public void onCheckedChanged(RadioGroup group, int checkedId) {
                lastRoleGroup = 1;
                onRoleChanged();
            }
        });
        funcSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                onRoleChanged();
            }

            @Override
            public void onNothingSelected(AdapterView<?> parent) {
            }
        });
        refresh.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                refreshStatus();
            }
        });
        return scroll;
    }

    private TextView section(String text) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(17);
        view.setTypeface(Typeface.DEFAULT_BOLD);
        view.setTextColor(Color.BLACK);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(14);
        lp.bottomMargin = dp(4);
        view.setLayoutParams(lp);
        return view;
    }

    private TextView label(String text) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(14);
        view.setTextColor(Color.DKGRAY);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(10);
        view.setLayoutParams(lp);
        return view;
    }

    private void addRole(RadioGroup group, int id, String text) {
        RadioButton button = new RadioButton(this);
        button.setId(id);
        button.setText(text);
        button.setTextSize(14);
        group.addView(button);
    }

    private Button makeButton(String text) {
        Button button = new Button(this);
        button.setText(text);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.rightMargin = dp(8);
        button.setLayoutParams(lp);
        return button;
    }

    private LinearLayout.LayoutParams matchWrap() {
        return new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    private void onRoleChanged() {
        if (refreshing || !uiReady) {
            return;
        }
        boolean device0 = usb0Group.getCheckedRadioButtonId() == ID_USB0_DEVICE;
        boolean device1 = usb1Group.getCheckedRadioButtonId() == ID_USB1_DEVICE;
        if (device0 && device1) {
            // Only one configfs gadget exists; keep the port the user just
            // changed as the device and move the other port back to host.
            refreshing = true;
            if (lastRoleGroup == 0) {
                usb1Group.check(ID_USB1_HOST);
            } else {
                usb0Group.check(ID_USB0_HOST);
            }
            refreshing = false;
        }
        applySelection();
    }

    private void applySelection() {
        String usb0 = usb0Group.getCheckedRadioButtonId() == ID_USB0_HOST ? "host" : "device";
        String usb1 = usb1Group.getCheckedRadioButtonId() == ID_USB1_DEVICE ? "device" : "host";
        if ("device".equals(usb0) && "device".equals(usb1)) {
            Toast.makeText(this, "同一时间只能有一个端口处于设备模式",
                    Toast.LENGTH_SHORT).show();
            return;
        }
        String func = funcKeys[funcSpinner.getSelectedItemPosition()];
        String command = SCRIPT + " save " + usb0 + " " + usb1 + " " + func
                + " >/dev/null 2>&1; " + SCRIPT + " apply " + usb0 + " " + usb1 + " "
                + func;
        summaryView.setText("正在应用：" + usb0 + " / " + usb1 + " / " + func);
        runCommand(command, "正在应用…");
        try {
            startService(new Intent(this, UsbDualService.class));
        } catch (Exception ignored) {
        }
        ui.postDelayed(new Runnable() {
            @Override
            public void run() {
                refreshStatus();
            }
        }, 5000);
        ui.postDelayed(new Runnable() {
            @Override
            public void run() {
                refreshStatus();
            }
        }, 14000);
    }

    private void refreshStatus() {
        runCommand(SCRIPT + " status", null);
    }

    private void runCommand(String command, String toast) {
        new Thread(new Runnable() {
            @Override
            public void run() {
                final String output = execRoot(command);
                ui.post(new Runnable() {
                    @Override
                    public void run() {
                        renderStatus(output);
                        if (toast != null) {
                            Toast.makeText(MainActivity.this, toast, Toast.LENGTH_SHORT).show();
                        }
                    }
                });
            }
        }).start();
    }

    private void renderStatus(String output) {
        refreshing = true;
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
        String state = values.get("usb_state");
        String udisk = values.get("udisk");
        String rc = values.get("rc");
        String devicePort = values.get("device_port");

        if ("usb0".equals(devicePort) || "device".equals(role0)) {
            usb0Group.check(ID_USB0_DEVICE);
        } else if ("host".equals(role0)) {
            usb0Group.check(ID_USB0_HOST);
        }
        if ("usb1".equals(devicePort) || "device".equals(role1)) {
            usb1Group.check(ID_USB1_DEVICE);
        } else if ("host".equals(role1)) {
            usb1Group.check(ID_USB1_HOST);
        }
        if (config != null) {
            if (config.contains("ptp")) {
                funcSpinner.setSelection(1);
            } else if (config.contains("midi")) {
                funcSpinner.setSelection(2);
            } else if (config.contains("rndis")) {
                funcSpinner.setSelection(3);
            } else if (config.contains("mtp")) {
                funcSpinner.setSelection(0);
            } else {
                funcSpinner.setSelection(4);
            }
        }

        String summary;
        if ("usb0".equals(devicePort)) {
            summary = "被控端口 USB0（" + readableConfig(config) + "）   USB1：主机";
        } else if ("usb1".equals(devicePort)) {
            summary = "USB0：主机   被控端口 USB1（" + readableConfig(config) + "）";
        } else {
            summary = "USB0：主机   USB1：主机（当前无被控端口）";
        }
        summaryView.setText(summary);

        StringBuilder detail = new StringBuilder();
        detail.append("端口 0 当前角色：").append(role0 == null ? "未知" : role0).append('\n');
        detail.append("端口 1 当前角色：").append(role1 == null ? "未知" : role1).append('\n');
        detail.append("当前被控端口：").append(devicePort == null ? "未知" : devicePort).append('\n');
        detail.append("连接模式：").append(config == null ? "未知" : config).append('\n');
        detail.append("枚举状态：").append(state == null ? "未知" : state).append('\n');
        if (role0 == null) {
            for (String line : output.split("\n")) {
                if (line.startsWith("error=") || line.startsWith("rc=")) {
                    detail.append("诊断：").append(line).append('\n');
                }
            }
        }
        if (udisk != null && !udisk.isEmpty()) {
            detail.append("端口 1 U 盘：").append(udisk).append('\n');
        }
        if (rc != null && !"0".equals(rc)) {
            detail.append("上次操作返回码：").append(rc);
        }
        detailView.setText(detail.toString().trim());
        updateNotification(summary);
        refreshing = false;
        uiReady = true;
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

    private void createNotificationChannel() {
        NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID, "USB 双口状态", NotificationManager.IMPORTANCE_LOW);
        channel.setDescription("显示 USB0/USB1 当前角色与连接模式");
        nm.createNotificationChannel(channel);
    }

    private void updateNotification(String text) {
        NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        PendingIntent pending = PendingIntent.getActivity(
                this, 0, new Intent(this, MainActivity.class),
                PendingIntent.FLAG_UPDATE_CURRENT);
        Notification notification = new Notification.Builder(this, CHANNEL_ID)
                .setSmallIcon(android.R.drawable.stat_notify_sync)
                .setContentTitle("USB 双口状态")
                .setContentText(text)
                .setStyle(new Notification.BigTextStyle().bigText(text))
                .setContentIntent(pending)
                .setOngoing(true)
                .build();
        nm.notify(NOTIFICATION_ID, notification);
    }

    private String execRoot(String command) {
        StringBuilder output = new StringBuilder();
        try {
            ProcessBuilder builder = null;
            for (String su : SU_CANDIDATES) {
                try {
                    builder = new ProcessBuilder(su, "-c", command);
                    builder.redirectErrorStream(true);
                    Process probe = builder.start();
                    BufferedReader reader = new BufferedReader(
                            new InputStreamReader(probe.getInputStream()));
                    String line;
                    while ((line = reader.readLine()) != null) {
                        output.append(line).append('\n');
                    }
                    int rc = probe.waitFor();
                    if (rc != 0) {
                        output.append("rc=").append(rc).append('\n');
                    }
                    return output.toString();
                } catch (Exception e) {
                    output.append("error=").append(e.getClass().getSimpleName())
                            .append('\n');
                }
            }
        } catch (Exception e) {
            output.append("error=").append(e.getClass().getSimpleName()).append('\n');
        }
        return output.toString();
    }
}
