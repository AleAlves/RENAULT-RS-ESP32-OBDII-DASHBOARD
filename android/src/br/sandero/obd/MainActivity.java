package br.sandero.obd;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothSocket;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.UUID;

/** Uma tela: escolhe o adaptador pareado, roda o diagnóstico e compartilha o relatório. */
public final class MainActivity extends Activity {
    private static final UUID SERIAL_PORT = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");
    private static final long RATE_TEST_MS = 10_000;
    private static final int PERMISSION_REQUEST = 1;
    private static final int PADDING_DP = 16;
    private static final float TEXT_SP = 14;
    private static final String[] NAME_HINTS = {"OBD", "ELM", "VLINK", "V-LINK", "SCAN"};

    private final StringBuilder report = new StringBuilder();
    private TextView log;
    private ScrollView scroll;
    private Button start;
    private volatile BluetoothSocket socket;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        int padding = Math.round(PADDING_DP * getResources().getDisplayMetrics().density);

        start = new Button(this);
        start.setText("Conectar e diagnosticar");
        start.setOnClickListener(v -> chooseAdapter());

        Button share = new Button(this);
        share.setText("Compartilhar relatório");
        share.setOnClickListener(v -> share());

        log = new TextView(this);
        log.setTypeface(Typeface.MONOSPACE);
        log.setTextSize(TEXT_SP);
        log.setTextIsSelectable(true);
        scroll = new ScrollView(this);
        scroll.addView(log);

        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(padding, padding, padding, padding);
        column.addView(start);
        column.addView(share);
        column.addView(scroll);

        FrameLayout root = new FrameLayout(this);
        root.setFitsSystemWindows(true); // não desenhar sob as barras do sistema
        root.addView(column);
        setContentView(root);

        say("Ligue o carro, plugue o adaptador e pareie-o no Bluetooth do celular (PIN 1234 ou 0000).");
    }

    private void chooseAdapter() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S
                && checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.BLUETOOTH_CONNECT}, PERMISSION_REQUEST);
            return;
        }
        BluetoothManager manager = getSystemService(BluetoothManager.class);
        BluetoothAdapter adapter = manager == null ? null : manager.getAdapter();
        if (adapter == null || !adapter.isEnabled()) {
            say("Ligue o Bluetooth do celular e toque de novo.");
            return;
        }
        List<BluetoothDevice> devices = new ArrayList<>(adapter.getBondedDevices());
        if (devices.isEmpty()) {
            say("Nenhum aparelho pareado. Pareie o adaptador nas configurações de Bluetooth.");
            return;
        }
        List<BluetoothDevice> likely = new ArrayList<>();
        for (BluetoothDevice device : devices) {
            if (looksLikeAdapter(device.getName())) likely.add(device);
        }
        if (likely.size() == 1) {
            run(likely.get(0));
            return;
        }
        CharSequence[] names = new CharSequence[devices.size()];
        for (int i = 0; i < names.length; i++) names[i] = String.valueOf(devices.get(i).getName());
        new AlertDialog.Builder(this)
                .setTitle("Qual é o adaptador?")
                .setItems(names, (dialog, which) -> run(devices.get(which)))
                .show();
    }

    private static boolean looksLikeAdapter(String name) {
        if (name == null) return false;
        String upper = name.toUpperCase(java.util.Locale.ROOT);
        for (String hint : NAME_HINTS) if (upper.contains(hint)) return true;
        return false;
    }

    @Override
    public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        if (results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED) chooseAdapter();
        else say("Sem a permissão de Bluetooth o app não acha o adaptador.");
    }

    private void run(BluetoothDevice device) {
        report.setLength(0);
        log.setText("");
        start.setEnabled(false);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        say("Conectando em " + device.getName() + "…");
        new Thread(() -> diagnose(device)).start();
    }

    private void diagnose(BluetoothDevice device) {
        Elm elm = null;
        try {
            connect(device);
            elm = new Elm(socket.getInputStream(), socket.getOutputStream());
            elm.probe(RATE_TEST_MS, line -> runOnUiThread(() -> say(line)));
        } catch (IOException | SecurityException e) {
            runOnUiThread(() -> say("\nERRO: " + e.getMessage()));
        } finally {
            close();
            List<String> raw = elm == null ? new ArrayList<>() : elm.rawLog();
            runOnUiThread(() -> {
                if (!raw.isEmpty()) report.append("\n--- respostas cruas ---\n").append(String.join("\n", raw));
                start.setEnabled(true);
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            });
        }
    }

    private void connect(BluetoothDevice device) throws IOException {
        try {
            socket = device.createRfcommSocketToServiceRecord(SERIAL_PORT);
            socket.connect();
        } catch (IOException first) {
            close(); // vários clones só aceitam a conexão sem autenticação
            socket = device.createInsecureRfcommSocketToServiceRecord(SERIAL_PORT);
            socket.connect();
        }
    }

    private void close() {
        BluetoothSocket open = socket;
        if (open == null) return;
        try {
            open.close();
        } catch (IOException ignored) {
            // já estava fechada
        }
    }

    private void say(String line) {
        report.append(line).append('\n');
        log.append(line + "\n");
        scroll.post(() -> scroll.fullScroll(View.FOCUS_DOWN));
    }

    private void share() {
        Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("text/plain");
        send.putExtra(Intent.EXTRA_SUBJECT, "Relatório OBD");
        send.putExtra(Intent.EXTRA_TEXT, report.toString());
        startActivity(Intent.createChooser(send, "Compartilhar relatório"));
    }

    @Override
    protected void onDestroy() {
        close();
        super.onDestroy();
    }
}
