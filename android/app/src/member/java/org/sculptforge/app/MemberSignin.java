// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Member sign-in, the Android side (docs/design/member-signin.md; the native side is src/app/MemberSignin.cpp, which calls
// these static methods and reads state()). Only the builds for members carry this class (Gradle -PsfMember).
//
// - The member code and a random install id are kept encrypted with an AES-GCM key in the Android Keystore (never
//   exportable; StrongBox when the device has it), in this app's private preferences, which are never backed up.
// - A device key: EC P-256 in the Android Keystore (never exportable). Each request is signed with it, so the service can
//   tell this device from a copy of its install id (proof of possession); its public half goes with each request.
// - Requests: POST https://<MEMBER_HOST>/v1/token {code, install_hash, app_version, device_key, device_name, ts, sig}, and
//   /v1/devices/remove (the same + remove) when the membership has its devices (2) and the member signs one out. TLS through
//   the platform (system trust only, no cleartext: res/xml/member_network_security.xml), 10 s timeouts, no redirects, at
//   most 4 KB read back. The install id itself never leaves the device, only its hash; the device name is Build.MODEL.
// - This class never decides who is a member: it hands the answer's body to the app, which checks the signature.
// - Nothing here logs (no code, install id or token can reach the system log).
package org.sculptforge.app;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.os.SystemClock;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.KeyPairGenerator;
import java.security.KeyStore;
import java.security.MessageDigest;
import java.security.PrivateKey;
import java.security.PublicKey;
import java.security.SecureRandom;
import java.security.Signature;
import java.security.spec.ECGenParameterSpec;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import javax.net.ssl.HttpsURLConnection;

public final class MemberSignin {
    private static final String HOST = BuildConfig.MEMBER_HOST;
    private static final int TIMEOUT_MS = 10000;
    private static final int MAX_BODY = 4096;
    private static final long MIN_GAP_MS = 60_000; // the service allows one request per install a minute
    private static final String PREFS = "sf_member";
    private static final String KEY_ALIAS = "sf_member_v1";
    private static final String DEVICE_ALIAS = "sf_member_device_v1";
    private static final String DEVICE_DOMAIN = "sculptforge-member-device-v1\0";
    private static final String CODE_PATTERN = "[0-9A-HJKMNP-TV-Z]{26}"; // normalized Crockford base32

    private static final Object lock = new Object();
    private static final ExecutorService io = Executors.newSingleThreadExecutor(r -> {
        Thread t = new Thread(r, "sf-member");
        t.setDaemon(true);
        return t;
    });
    private static Context app;
    private static boolean started;
    // Guarded by lock (read by state() on SDL's thread):
    private static String installId = "";
    private static boolean hasCode;
    private static int queued;
    private static int gen;
    private static String net = "none";
    private static String body = "";
    private static String devices = ""; // the 409's list, as the report's devices= value
    private static boolean removing;
    // The io thread's own:
    private static String pendingCode; // a code just typed, kept only in memory until the app commits it
    private static long lastRequestMs = -MIN_GAP_MS; // (SystemClock.elapsedRealtime: a clock set back doesn't block requests)
    private static long clockOffsetS; // the service's time minus ours, from its Date header (a wrong clock still signs in)

    private MemberSignin() {}

    public static void start(Activity activity) {
        synchronized (lock) {
            if (started) return;
            started = true;
            app = activity.getApplicationContext();
            queued++;
        }
        io.execute(() -> {
            String id = loadInstallId();
            boolean code = read("code") != null;
            synchronized (lock) {
                installId = id;
                hasCode = code;
            }
            if (code) request(null);
            else finish("none", "");
        });
    }

    public static boolean submit(String code) {
        if (code == null || !code.matches(CODE_PATTERN)) return false;
        synchronized (lock) {
            if (!started) return false;
            queued++;
        }
        io.execute(() -> {
            pendingCode = code;
            lastRequestMs = -MIN_GAP_MS; // (a typed code is always asked at once)
            request(code);
        });
        return true;
    }

    public static void commit(boolean keep) {
        io.execute(() -> {
            String code = pendingCode;
            pendingCode = null;
            if (!keep || code == null) return;
            boolean stored = write("code", code);
            synchronized (lock) {
                hasCode = hasCode || stored;
            }
        });
    }

    public static void check() {
        synchronized (lock) {
            if (!started || !hasCode) return;
            queued++;
        }
        io.execute(() -> {
            if (SystemClock.elapsedRealtime() - lastRequestMs < MIN_GAP_MS) finish("soon", "");  // (too soon: decide from memory)
            else request(null);
        });
    }

    public static void forget() {
        synchronized (lock) {
            if (!started) return;
        }
        io.execute(() -> {
            pendingCode = null;
            prefs().edit().remove("code").commit();
            synchronized (lock) {
                hasCode = false;
            }
        });
    }

    // The membership has all its devices: sign out the one with this id, then ask again with the pending code.
    public static void removeDevice(String id) {
        if (id == null || !id.matches("[0-9a-f]{12}")) return;
        synchronized (lock) {
            if (!started) return;
            queued++;
            removing = true;
        }
        io.execute(() -> {
            String code = pendingCode != null ? pendingCode : read("code");
            int status = code == null ? -1 : post("/v1/devices/remove", code, "remove:" + id, id);
            synchronized (lock) {
                removing = false;
            }
            if (status == 200) request(code);
            else finish(status == 429 ? "limited" : "offline", "");
        });
    }

    public static String state() {
        synchronized (lock) {
            return "sfsignin 1\ninstall=" + installId + "\ncode=" + (hasCode ? "1" : "0") + "\nbusy=" + (queued > 0 ? "1" : "0")
                + "\ngen=" + gen + "\nnet=" + net + "\nbody=" + body + "\nremoving=" + (removing ? "1" : "0")
                + (net.equals("devices") ? "\ndevices=" + devices : "") + "\n";
        }
    }

    // --- the io thread ---

    private static void finish(String how, String answer) {
        synchronized (lock) {
            net = how;
            body = answer;
            gen++;
            if (queued > 0) queued--;
        }
    }

    private static void request(String code) {
        if (code == null) code = read("code");
        if (code == null) {
            finish("none", "");
            return;
        }
        lastRequestMs = SystemClock.elapsedRealtime();
        long offset = clockOffsetS;
        int status = post("/v1/token", code, "token", null);
        if (status == 400 && Math.abs(clockOffsetS - offset) > 300) status = post("/v1/token", code, "token", null); // (clock learnt: once more)
        // (423: this member's code was used on too many new devices lately; 403: this device's key no longer matches; -1:
        // nothing came back, or not ours: "offline"; any other status: "failed")
        if (status != 200 && status != 409) finish(status == 429 ? "limited" : status == 423 ? "newdevices" : status == 403 ? "refused" : status < 0 ? "offline" : "failed", "");
    }

    // One signed request. /v1/token: finishes itself on 200 (the body) and 409 (the device list); every other case is left to
    // the caller. Returns the HTTP status, or -1 when nothing came back.
    private static int post(String path, String code, String route, String remove) {
        String id;
        synchronized (lock) {
            id = installId;
        }
        if (id.isEmpty()) return -1;
        HttpsURLConnection c = null;
        try {
            String install = installHash(id);
            long ts = System.currentTimeMillis() / 1000 + clockOffsetS;
            Signature sig = Signature.getInstance("SHA256withECDSA");
            sig.initSign(devicePrivateKey());
            sig.update((DEVICE_DOMAIN + route + "\n" + install + "\n" + ts).getBytes(StandardCharsets.UTF_8));
            JSONObject req = new JSONObject();
            req.put("code", code);
            req.put("install_hash", install);
            req.put("app_version", BuildConfig.VERSION_NAME.replaceAll("[^0-9A-Za-z.+-]", ""));
            req.put("device_key", Base64.encodeToString(devicePublicKey().getEncoded(), Base64.NO_WRAP));
            req.put("device_name", deviceName());
            req.put("ts", ts);
            req.put("sig", Base64.encodeToString(sig.sign(), Base64.NO_WRAP));
            if (remove != null) req.put("remove", remove);
            byte[] out = req.toString().getBytes(StandardCharsets.UTF_8);
            c = (HttpsURLConnection) new URL("https://" + HOST + path).openConnection();
            c.setInstanceFollowRedirects(false);
            c.setUseCaches(false);
            c.setConnectTimeout(TIMEOUT_MS);
            c.setReadTimeout(TIMEOUT_MS);
            c.setRequestMethod("POST");
            c.setDoOutput(true);
            c.setFixedLengthStreamingMode(out.length);
            c.setRequestProperty("Content-Type", "application/json");
            try (OutputStream os = c.getOutputStream()) {
                os.write(out);
            }
            int status = c.getResponseCode();
            long date = c.getDate(); // (the service's clock: only ever used for the next request's time, which it checks itself)
            if (date > 0) clockOffsetS = date / 1000 - System.currentTimeMillis() / 1000;
            if (!path.equals("/v1/token") || (status != 200 && status != 409)) return status;
            String text = readCapped(status == 200 ? c.getInputStream() : c.getErrorStream());
            if (text == null) return -1; // (too long: not ours)
            if (status == 200) {
                if (text.isEmpty() || !text.matches("[A-Za-z0-9_-]*")) return -1; // (not an answer of ours: a portal page...)
                finish("ok", text);
                return 200;
            }
            String list = deviceList(text);
            if (list == null) return -1;
            synchronized (lock) {
                devices = list;
            }
            finish("devices", "");
            return 409;
        } catch (Exception e) {
            return -1;
        } finally {
            if (c != null) c.disconnect();
        }
    }

    private static String readCapped(InputStream stream) throws Exception {
        if (stream == null) return "";
        ByteArrayOutputStream got = new ByteArrayOutputStream();
        try (InputStream in = stream) {
            byte[] buf = new byte[1024];
            int n;
            while ((n = in.read(buf)) > 0) {
                got.write(buf, 0, n);
                if (got.size() > MAX_BODY) return null;
            }
        }
        return got.toString("UTF-8").trim();
    }

    // {"devices":[{id,name,last_seen}]} as id,lastSeen,base64url(name);... (the app checks every field again).
    private static String deviceList(String json) {
        try {
            JSONArray a = new JSONObject(json).getJSONArray("devices");
            StringBuilder s = new StringBuilder();
            for (int i = 0; i < a.length() && i < 8; ++i) {
                JSONObject d = a.getJSONObject(i);
                String id = d.getString("id");
                if (!id.matches("[0-9a-f]{12}")) return null;
                String name = d.optString("name", "").replaceAll("[^\\x20-\\x7e]", "");
                if (name.length() > 40) name = name.substring(0, 40);
                if (s.length() > 0) s.append(';');
                s.append(id).append(',').append(Math.max(0, d.getLong("last_seen"))).append(',')
                    .append(Base64.encodeToString(name.getBytes(StandardCharsets.UTF_8), Base64.URL_SAFE | Base64.NO_WRAP | Base64.NO_PADDING));
            }
            return s.toString();
        } catch (Exception e) {
            return null;
        }
    }

    private static String deviceName() {
        String m = Build.MODEL == null ? "" : Build.MODEL.replaceAll("[^\\x20-\\x7e]", "").trim();
        // TEST BUILD ONLY: the device list tells this app from the normal one on the same tablet (the service takes 40 characters at most)
        if (m.length() > 35) m = m.substring(0, 35).trim();
        return m.isEmpty() ? "BETA" : m + " BETA";
    }

    // --- the device key (EC P-256, Keystore, signing only) ---

    private static PrivateKey devicePrivateKey() throws Exception {
        KeyStore ks = KeyStore.getInstance("AndroidKeyStore");
        ks.load(null);
        if (!ks.containsAlias(DEVICE_ALIAS)) makeDeviceKey();
        return (PrivateKey) ks.getKey(DEVICE_ALIAS, null);
    }

    private static PublicKey devicePublicKey() throws Exception {
        KeyStore ks = KeyStore.getInstance("AndroidKeyStore");
        ks.load(null);
        if (!ks.containsAlias(DEVICE_ALIAS)) makeDeviceKey();
        return ks.getCertificate(DEVICE_ALIAS).getPublicKey();
    }

    private static void makeDeviceKey() throws Exception {
        for (boolean strongBox : new boolean[] {true, false}) {
            try {
                KeyPairGenerator g = KeyPairGenerator.getInstance(KeyProperties.KEY_ALGORITHM_EC, "AndroidKeyStore");
                KeyGenParameterSpec.Builder spec = new KeyGenParameterSpec.Builder(DEVICE_ALIAS, KeyProperties.PURPOSE_SIGN)
                    .setAlgorithmParameterSpec(new ECGenParameterSpec("secp256r1"))
                    .setDigests(KeyProperties.DIGEST_SHA256);
                if (strongBox) spec.setIsStrongBoxBacked(true);
                g.initialize(spec.build());
                g.generateKeyPair();
                return;
            } catch (Exception e) {
                if (!strongBox) throw e; // (no StrongBox on this device: the regular Keystore)
            }
        }
    }

    private static String installHash(String id) throws Exception {
        MessageDigest d = MessageDigest.getInstance("SHA-256");
        d.update("sf-install-v1\0".getBytes(StandardCharsets.UTF_8));
        d.update(id.getBytes(StandardCharsets.UTF_8));
        StringBuilder s = new StringBuilder();
        for (byte b : d.digest()) s.append(String.format("%02x", b & 0xff));
        return s.toString();
    }

    private static String loadInstallId() {
        String id = read("install");
        if (id != null && id.matches("[0-9a-f]{32}")) return id;
        boolean stored = prefs().getString("install", null) != null; // (there, but unreadable now: keep it, don't overwrite)
        byte[] r = new byte[16];
        new SecureRandom().nextBytes(r);
        StringBuilder s = new StringBuilder();
        for (byte b : r) s.append(String.format("%02x", b & 0xff));
        id = s.toString();
        if (!stored) write("install", id); // (else, or if the Keystore fails, this id lives for this run only)
        return id;
    }

    // --- encrypted preferences (AES-GCM, Keystore key) ---

    private static SharedPreferences prefs() {
        return app.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    private static SecretKey key() throws Exception {
        KeyStore ks = KeyStore.getInstance("AndroidKeyStore");
        ks.load(null);
        if (ks.containsAlias(KEY_ALIAS)) return ((KeyStore.SecretKeyEntry) ks.getEntry(KEY_ALIAS, null)).getSecretKey();
        for (boolean strongBox : new boolean[] {true, false}) {
            if (strongBox && Build.VERSION.SDK_INT < 28) continue;
            try {
                KeyGenerator g = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore");
                KeyGenParameterSpec.Builder spec = new KeyGenParameterSpec.Builder(KEY_ALIAS,
                        KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                    .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                    .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                    .setKeySize(256);
                if (strongBox) spec.setIsStrongBoxBacked(true);
                g.init(spec.build());
                return g.generateKey();
            } catch (Exception e) {
                if (!strongBox) throw e; // (no StrongBox on this device: the regular Keystore)
            }
        }
        throw new IllegalStateException("no key");
    }

    private static boolean write(String name, String value) {
        try {
            Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
            c.init(Cipher.ENCRYPT_MODE, key());
            byte[] iv = c.getIV();
            byte[] ct = c.doFinal(value.getBytes(StandardCharsets.UTF_8));
            byte[] all = new byte[iv.length + ct.length];
            System.arraycopy(iv, 0, all, 0, iv.length);
            System.arraycopy(ct, 0, all, iv.length, ct.length);
            return prefs().edit().putString(name, Base64.encodeToString(all, Base64.NO_WRAP)).commit();
        } catch (Exception e) {
            return false;
        }
    }

    private static String read(String name) {
        try {
            String stored = prefs().getString(name, null);
            if (stored == null) return null;
            byte[] all = Base64.decode(stored, Base64.NO_WRAP);
            if (all.length < 12 + 16) return null;
            Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
            c.init(Cipher.DECRYPT_MODE, key(), new GCMParameterSpec(128, all, 0, 12));
            return new String(c.doFinal(all, 12, all.length - 12), StandardCharsets.UTF_8);
        } catch (Exception e) {
            return null; // (a key lost with a restore to another device: as if never signed in)
        }
    }
}
