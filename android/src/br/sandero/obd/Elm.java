package br.sandero.obd;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Pattern;

/**
 * Conversa com um adaptador ELM327. Só leitura: comandos AT (do adaptador) e modo 01 do OBD-II.
 * Java puro, sem Android, para poder ser testado no PC com um adaptador simulado.
 */
public final class Elm {
    private static final char PROMPT = '>';          // o ELM327 termina toda resposta com ele
    private static final long COMMAND_TIMEOUT_MS = 3000;
    private static final long RESET_TIMEOUT_MS = 6000;   // o ATZ reinicia o chip
    private static final long SEARCH_TIMEOUT_MS = 20000; // o 1º pedido ao carro procura o protocolo
    private static final long POLL_MS = 1;
    private static final int RAW_LOG_LIMIT = 200;        // o teste de velocidade faria o relatório explodir
    private static final int PID_BLOCK = 0x20;           // cada mapa de suportados cobre 32 PIDs
    private static final int[] RATE_PIDS = {0x0C, 0x0D, 0x11}; // RPM, velocidade, borboleta

    private static final Pattern LENGTH_LINE = Pattern.compile("[0-9A-F]{3}");
    private static final Pattern FRAME_LINE = Pattern.compile("[0-9A-F]:[0-9A-F]+");
    private static final Pattern HEX_LINE = Pattern.compile("(?:[0-9A-F]{2})+");

    public interface Output {
        void say(String line);
    }

    private interface Conversion {
        double apply(int a, int b);
    }

    private static final class Pid {
        final String name;
        final String unit;
        final int size;
        final Conversion convert;

        Pid(String name, String unit, int size, Conversion convert) {
            this.name = name;
            this.unit = unit;
            this.size = size;
            this.convert = convert;
        }
    }

    private static final Map<Integer, Pid> PIDS = new LinkedHashMap<>();

    private static void pid(int id, String name, String unit, int size, Conversion convert) {
        PIDS.put(id, new Pid(name, unit, size, convert));
    }

    // Conversões da SAE J1979; a e b são o primeiro e o segundo byte.
    static {
        Conversion percent = (a, b) -> a * 100.0 / 255;
        Conversion celsius = (a, b) -> a - 40;
        Conversion trim = (a, b) -> (a - 128) * 100.0 / 128;
        Conversion lambda = (a, b) -> (a * 256 + b) * 2.0 / 65536;
        Conversion plain = (a, b) -> a;
        pid(0x04, "Carga do motor", "%", 1, percent);
        pid(0x05, "Temperatura da água", "°C", 1, celsius);
        pid(0x06, "Correção de combustível curta", "%", 1, trim);
        pid(0x07, "Correção de combustível longa", "%", 1, trim);
        pid(0x0B, "Pressão do coletor", "kPa", 1, plain);
        pid(0x0C, "Rotação", "rpm", 2, (a, b) -> (a * 256 + b) / 4.0);
        pid(0x0D, "Velocidade", "km/h", 1, plain);
        pid(0x0E, "Avanço de ignição", "°", 1, (a, b) -> a / 2.0 - 64);
        pid(0x0F, "Temperatura do ar de admissão", "°C", 1, celsius);
        pid(0x10, "Fluxo de ar (MAF)", "g/s", 2, (a, b) -> (a * 256 + b) / 100.0);
        pid(0x11, "Borboleta", "%", 1, percent);
        pid(0x14, "Sonda lambda 1 (tensão)", "V", 2, (a, b) -> a / 200.0);
        pid(0x1F, "Tempo com motor ligado", "s", 2, (a, b) -> a * 256 + b);
        pid(0x24, "Sonda lambda 1 (banda larga)", "λ", 4, lambda);
        pid(0x2F, "Nível de combustível", "%", 1, percent);
        pid(0x33, "Pressão atmosférica", "kPa", 1, plain);
        pid(0x34, "Sonda lambda 1 (corrente)", "λ", 4, lambda);
        pid(0x42, "Tensão da central", "V", 2, (a, b) -> (a * 256 + b) / 1000.0);
        pid(0x43, "Carga absoluta", "%", 2, (a, b) -> (a * 256 + b) * 100.0 / 255);
        pid(0x44, "Lambda pedido pela central", "λ", 2, lambda);
        pid(0x45, "Borboleta relativa", "%", 1, percent);
        pid(0x46, "Temperatura ambiente", "°C", 1, celsius);
        pid(0x47, "Borboleta B", "%", 1, percent);
        pid(0x49, "Pedal do acelerador D", "%", 1, percent);
        pid(0x4A, "Pedal do acelerador E", "%", 1, percent);
        pid(0x4C, "Borboleta pedida", "%", 1, percent);
        pid(0x52, "Etanol no combustível", "%", 1, percent);
        pid(0x5C, "Temperatura do óleo", "°C", 1, celsius);
        pid(0x5E, "Consumo", "L/h", 2, (a, b) -> (a * 256 + b) / 20.0);
    }

    private final InputStream in;
    private final OutputStream out;
    private final List<String> raw = new ArrayList<>();

    public Elm(InputStream in, OutputStream out) {
        this.in = in;
        this.out = out;
    }

    public List<String> rawLog() {
        synchronized (raw) {
            return new ArrayList<>(raw);
        }
    }

    List<String> send(String command, long timeoutMs) throws IOException {
        if (!command.startsWith("AT") && !command.startsWith("01")) {
            throw new IOException("Comando recusado, fora do modo de leitura: " + command);
        }
        while (in.available() > 0) in.read(); // sobra de uma resposta atrasada
        out.write((command + "\r").getBytes(StandardCharsets.US_ASCII));
        out.flush();
        StringBuilder reply = new StringBuilder();
        long deadline = System.nanoTime() + timeoutMs * 1_000_000;
        while (reply.indexOf(String.valueOf(PROMPT)) < 0) {
            if (in.available() > 0) {
                reply.append((char) in.read());
            } else if (System.nanoTime() > deadline) {
                throw new IOException("O adaptador não respondeu a " + command);
            } else {
                pause();
            }
        }
        List<String> lines = new ArrayList<>();
        for (String line : reply.substring(0, reply.indexOf(String.valueOf(PROMPT))).split("\r")) {
            String clean = line.trim();
            if (!clean.isEmpty() && !clean.equals(command)) lines.add(clean);
        }
        synchronized (raw) {
            if (raw.size() < RAW_LOG_LIMIT) raw.add(command + " -> " + lines);
        }
        return lines;
    }

    private static void pause() throws IOException {
        try {
            Thread.sleep(POLL_MS);
        } catch (InterruptedException e) {
            throw new IOException("Teste interrompido");
        }
    }

    /** Pede um ou mais PIDs; expectedReplies > 0 faz o adaptador não esperar além disso. */
    Map<Integer, byte[]> query(int[] pids, int expectedReplies, long timeoutMs) throws IOException {
        StringBuilder command = new StringBuilder("01");
        for (int p : pids) command.append(String.format(Locale.ROOT, "%02X", p));
        if (expectedReplies > 0) command.append(expectedReplies);
        return parseReply(send(command.toString(), timeoutMs), pids);
    }

    private Map<Integer, byte[]> query(int pid) throws IOException {
        return query(new int[]{pid}, 0, COMMAND_TIMEOUT_MS);
    }

    /** Junta as linhas em mensagens hexadecimais, remontando respostas longas do CAN. */
    private static List<String> payloads(List<String> lines) {
        List<String> messages = new ArrayList<>();
        StringBuilder frames = new StringBuilder();
        int total = -1;
        for (String line : lines) {
            String compact = line.replace(" ", "").toUpperCase(Locale.ROOT);
            if (LENGTH_LINE.matcher(compact).matches()) {
                total = Integer.parseInt(compact, 16) * 2;
            } else if (FRAME_LINE.matcher(compact).matches()) {
                frames.append(compact.substring(2));
            } else if (HEX_LINE.matcher(compact).matches()) {
                messages.add(compact);
            }
        }
        if (frames.length() > 0) {
            boolean cut = total >= 0 && total < frames.length();
            messages.add(cut ? frames.substring(0, total) : frames.toString());
        }
        return messages;
    }

    static Map<Integer, byte[]> parseReply(List<String> lines, int[] wanted) {
        Map<Integer, byte[]> values = new HashMap<>();
        for (String message : payloads(lines)) {
            if (!message.startsWith("41")) continue;
            int at = 2;
            while (at + 2 <= message.length()) {
                int id = Integer.parseInt(message.substring(at, at + 2), 16);
                boolean isMap = id % PID_BLOCK == 0;
                int size = isMap ? 4 : PIDS.containsKey(id) ? PIDS.get(id).size : -1;
                if (!contains(wanted, id) || size < 0 || message.length() < at + 2 + size * 2) break;
                byte[] data = new byte[size];
                for (int i = 0; i < size; i++) {
                    int start = at + 2 + i * 2;
                    data[i] = (byte) Integer.parseInt(message.substring(start, start + 2), 16);
                }
                if (isMap && values.containsKey(id)) { // várias centrais: soma os mapas
                    for (int i = 0; i < size; i++) data[i] |= values.get(id)[i];
                }
                if (isMap || !values.containsKey(id)) values.put(id, data);
                at += 2 + size * 2;
            }
        }
        return values;
    }

    private static boolean contains(int[] list, int value) {
        for (int item : list) if (item == value) return true;
        return false;
    }

    private List<Integer> supportedPids() throws IOException {
        List<Integer> supported = new ArrayList<>();
        int base = 0;
        while (true) {
            byte[] map = query(new int[]{base}, 0, SEARCH_TIMEOUT_MS).get(base);
            if (map == null) break;
            for (int i = 0; i < PID_BLOCK; i++) {
                if ((map[i / 8] & (0x80 >> (i % 8))) != 0) supported.add(base + i + 1);
            }
            base += PID_BLOCK;
            if (!supported.contains(base)) break; // o último bit diz se existe o próximo mapa
        }
        supported.removeIf(p -> p % PID_BLOCK == 0);
        return supported;
    }

    private static String format(Pid pid, byte[] data) {
        double value = pid.convert.apply(data[0] & 0xFF, data.length > 1 ? data[1] & 0xFF : 0);
        return String.format(Locale.ROOT, "%.1f %s", value, pid.unit);
    }

    private String joined(String command) throws IOException {
        return String.join(" ", send(command, COMMAND_TIMEOUT_MS));
    }

    /** O diagnóstico completo, escrito linha a linha em output. */
    public void probe(long rateTestMs, Output output) throws IOException {
        send("ATZ", RESET_TIMEOUT_MS);
        for (String setup : new String[]{"ATE0", "ATL0", "ATS0", "ATH0", "ATSP0"}) {
            send(setup, COMMAND_TIMEOUT_MS);
        }
        output.say("Adaptador: " + joined("ATI"));
        output.say("Tensão na tomada OBD: " + joined("ATRV"));
        List<Integer> supported = supportedPids();
        if (supported.isEmpty()) throw new IOException("O carro não respondeu. A ignição está ligada?");
        output.say("Protocolo: " + joined("ATDP"));
        output.say("\nO carro informa " + supported.size() + " dados em tempo real. Leitura de agora:");
        List<String> unknown = new ArrayList<>();
        for (int id : supported) {
            Pid pid = PIDS.get(id);
            if (pid == null) {
                unknown.add(String.format(Locale.ROOT, "%02X", id));
                continue;
            }
            byte[] data = query(id).get(id);
            String value = data == null ? "sem resposta" : format(pid, data);
            output.say(String.format(Locale.ROOT, "  %02X  %s: %s", id, pid.name, value));
        }
        if (!unknown.isEmpty()) {
            output.say("  Outros suportados que o app ainda não traduz: " + String.join(", ", unknown));
        }
        rateTests(supported, rateTestMs, output);
        output.say("\nFim do diagnóstico.");
    }

    private interface Reading {
        boolean read() throws IOException;
    }

    private void rateTests(List<Integer> supported, long durationMs, Output output) {
        int[] pids = java.util.Arrays.stream(RATE_PIDS).filter(supported::contains).toArray();
        if (pids.length == 0) {
            output.say("Sem dados básicos para medir a velocidade.");
            return;
        }
        List<String> names = new ArrayList<>();
        for (int p : pids) names.add(PIDS.get(p).name);
        output.say("\nVelocidade, lendo " + String.join(", ", names) + " (" + durationMs / 1000 + " s cada teste):");
        measure("um pedido por dado", () -> oneByOne(pids, 0), durationMs, output);
        measure("um pedido por dado, sem espera extra", () -> oneByOne(pids, 1), durationMs, output);
        measure("tudo em um pedido (só CAN)",
                () -> query(pids, 0, COMMAND_TIMEOUT_MS).size() == pids.length, durationMs, output);
    }

    private boolean oneByOne(int[] pids, int expectedReplies) throws IOException {
        boolean all = true;
        for (int p : pids) {
            all &= query(new int[]{p}, expectedReplies, COMMAND_TIMEOUT_MS).containsKey(p);
        }
        return all;
    }

    private void measure(String label, Reading reading, long durationMs, Output output) {
        long start = System.nanoTime();
        int good = 0;
        int bad = 0;
        try {
            while (System.nanoTime() - start < durationMs * 1_000_000) {
                if (reading.read()) good++;
                else bad++;
            }
        } catch (IOException e) {
            output.say("  " + label + ": falhou (" + e.getMessage() + ")");
            return;
        }
        double seconds = (System.nanoTime() - start) / 1e9;
        output.say(String.format(Locale.ROOT, "  %s: %.1f atualizações completas/s, %d falhas",
                label, good / seconds, bad));
    }
}
