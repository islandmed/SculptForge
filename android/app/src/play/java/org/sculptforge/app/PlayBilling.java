// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.util.Base64;

import com.android.billingclient.api.AcknowledgePurchaseParams;
import com.android.billingclient.api.BillingClient;
import com.android.billingclient.api.BillingClientStateListener;
import com.android.billingclient.api.BillingFlowParams;
import com.android.billingclient.api.BillingResult;
import com.android.billingclient.api.PendingPurchasesParams;
import com.android.billingclient.api.ProductDetails;
import com.android.billingclient.api.Purchase;
import com.android.billingclient.api.QueryProductDetailsParams;
import com.android.billingclient.api.QueryPurchasesParams;

import org.json.JSONObject;

import java.nio.charset.StandardCharsets;
import java.security.KeyFactory;
import java.security.PublicKey;
import java.security.Signature;
import java.security.spec.X509EncodedKeySpec;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

// Google Play Billing for the Play build only (Gradle -PsfPlay adds this source folder and the library; no other build has
// either). The native side (src/app/StoreBilling.cpp) calls the static methods below and reads state(): the snapshot
// core/StoreMembership.h parses. A purchase counts only when it is PURCHASED and its signature, package and product check
// out against the Play licence key (BuildConfig.PLAY_LICENSE_KEY, from android/play-license-key.txt; none: nothing counts).
// Only then is it acknowledged. Nothing here logs a purchase token, an order id or a purchase's JSON.
public final class PlayBilling {
    static final String MONTHLY = "org.sculptforge.app.member.monthly";
    static final String YEARLY = "org.sculptforge.app.member.yearly";

    private static final Object lock = new Object();
    private static BillingClient client;
    private static String packageName = "";
    private static PublicKey key;
    private static boolean keyMissing;
    // The snapshot's fields (under lock).
    private static String billing = "starting", purchases = "unknown", flow = "idle", error = "";
    private static String memberProduct = "";
    private static boolean member, renewing, pending;
    private static int gen; // purchases answers so far (the app closes its gate only on an answer newer than its resume)
    private static final Map<String, ProductDetails> details = new HashMap<>();
    private static final Map<String, String> prices = new HashMap<>(), trials = new HashMap<>();

    private PlayBilling() {}

    public static void start(Activity activity) {
        synchronized (lock) {
            if (client != null) return;
            Context app = activity.getApplicationContext();
            packageName = app.getPackageName();
            key = licenceKey(BuildConfig.PLAY_LICENSE_KEY);
            keyMissing = key == null;
            client = BillingClient.newBuilder(app)
                    .setListener((result, list) -> onPurchases(result, list, true))
                    .enablePendingPurchases(PendingPurchasesParams.newBuilder().enableOneTimeProducts().build())
                    .enableAutoServiceReconnection()
                    .build();
        }
        connect();
    }

    private static void connect() {
        final BillingClient c;
        synchronized (lock) { c = client; }
        if (c == null) return;
        c.startConnection(new BillingClientStateListener() {
            @Override
            public void onBillingSetupFinished(BillingResult result) {
                final BillingClient c2;
                synchronized (lock) { c2 = client; }
                if (result.getResponseCode() == BillingClient.BillingResponseCode.OK && c2 != null
                        && c2.isFeatureSupported(BillingClient.FeatureType.SUBSCRIPTIONS).getResponseCode()
                                != BillingClient.BillingResponseCode.OK) {
                    // An old Play Store app without subscriptions: say so (the app shows it), never a silent lock
                    synchronized (lock) { billing = "unavailable"; error = "update the Play Store app"; ++gen; purchases = "error"; }
                } else if (result.getResponseCode() == BillingClient.BillingResponseCode.OK) {
                    synchronized (lock) { billing = "ready"; error = ""; }
                    queryProducts();
                    refresh();
                } else {
                    synchronized (lock) { billing = "unavailable"; error = shortText(result); purchases = "error"; ++gen; }
                }
            }

            @Override
            public void onBillingServiceDisconnected() {
                synchronized (lock) { billing = "starting"; } // (enableAutoServiceReconnection connects again on the next call)
            }
        });
    }

    // Asks Play for this account's subscriptions (Restore, the return to the foreground, every few hours).
    public static void refresh() {
        final BillingClient c;
        synchronized (lock) { c = client; }
        if (c == null) return;
        if (!c.isReady()) {
            connect();
            return;
        }
        final boolean noPrices;
        synchronized (lock) { noPrices = details.isEmpty(); }
        if (noPrices) queryProducts(); // (they failed while offline: Try again and Restore ask once more)
        c.queryPurchasesAsync(QueryPurchasesParams.newBuilder().setProductType(BillingClient.ProductType.SUBS).build(),
                (result, list) -> onPurchases(result, list, false));
    }

    private static void queryProducts() {
        final BillingClient c;
        synchronized (lock) { c = client; }
        if (c == null) return;
        List<QueryProductDetailsParams.Product> products = new ArrayList<>();
        for (String id : new String[] {MONTHLY, YEARLY})
            products.add(QueryProductDetailsParams.Product.newBuilder().setProductId(id)
                    .setProductType(BillingClient.ProductType.SUBS).build());
        c.queryProductDetailsAsync(QueryProductDetailsParams.newBuilder().setProductList(products).build(), (result, found) -> {
            if (result.getResponseCode() != BillingClient.BillingResponseCode.OK || found == null) {
                synchronized (lock) { error = shortText(result); }
                return;
            }
            synchronized (lock) {
                for (ProductDetails d : found.getProductDetailsList()) {
                    ProductDetails.SubscriptionOfferDetails base = baseOffer(d), trial = trialOffer(d);
                    if (base == null) continue;
                    details.put(d.getProductId(), d);
                    List<ProductDetails.PricingPhase> phases = base.getPricingPhases().getPricingPhaseList();
                    if (!phases.isEmpty()) prices.put(d.getProductId(), phases.get(phases.size() - 1).getFormattedPrice());
                    if (trial != null) {
                        ProductDetails.PricingPhase first = trial.getPricingPhases().getPricingPhaseList().get(0);
                        trials.put(d.getProductId(), first.getBillingPeriod());
                    }
                }
            }
        });
    }

    // The base plan (no offer id) and, when this account may have one, a free-trial offer (its first phase costs nothing).
    private static ProductDetails.SubscriptionOfferDetails baseOffer(ProductDetails d) {
        List<ProductDetails.SubscriptionOfferDetails> offers = d.getSubscriptionOfferDetails();
        if (offers == null) return null;
        for (ProductDetails.SubscriptionOfferDetails o : offers) if (o.getOfferId() == null) return o;
        return null;
    }

    private static ProductDetails.SubscriptionOfferDetails trialOffer(ProductDetails d) {
        List<ProductDetails.SubscriptionOfferDetails> offers = d.getSubscriptionOfferDetails();
        if (offers == null) return null;
        for (ProductDetails.SubscriptionOfferDetails o : offers) {
            List<ProductDetails.PricingPhase> phases = o.getPricingPhases().getPricingPhaseList();
            if (o.getOfferId() != null && !phases.isEmpty() && phases.get(0).getPriceAmountMicros() == 0) return o;
        }
        return null;
    }

    // Opens Play's purchase window for one plan (the trial offer when this account may have it). False: not ready yet.
    public static boolean buy(final Activity activity, final String productId) {
        final BillingClient c;
        final ProductDetails d;
        synchronized (lock) {
            c = client;
            d = details.get(productId);
        }
        if (c == null || d == null || !c.isReady() || !(MONTHLY.equals(productId) || YEARLY.equals(productId))) return false;
        ProductDetails.SubscriptionOfferDetails offer = trialOffer(d);
        if (offer == null) offer = baseOffer(d);
        if (offer == null) return false;
        final BillingFlowParams params = BillingFlowParams.newBuilder()
                .setProductDetailsParamsList(Collections.singletonList(BillingFlowParams.ProductDetailsParams.newBuilder()
                        .setProductDetails(d).setOfferToken(offer.getOfferToken()).build()))
                .build();
        synchronized (lock) { flow = "open"; }
        activity.runOnUiThread(() -> {
            BillingResult r = c.launchBillingFlow(activity, params);
            if (r.getResponseCode() != BillingClient.BillingResponseCode.OK)
                synchronized (lock) { flow = "error"; error = shortText(r); }
        });
        return true;
    }

    // Play's own subscription page for this app (cancel, change plan or card): a Play address, never ours.
    public static void manage(final Activity activity) {
        final String product;
        synchronized (lock) { product = memberProduct.isEmpty() ? "" : "sku=" + memberProduct + "&"; }
        final Uri uri = Uri.parse("https://play.google.com/store/account/subscriptions?" + product + "package=" + packageName);
        activity.runOnUiThread(() -> {
            try {
                activity.startActivity(new Intent(Intent.ACTION_VIEW, uri));
            } catch (Exception e) {
                synchronized (lock) { error = "no app opens the store page"; }
            }
        });
    }

    private static void onPurchases(BillingResult result, List<Purchase> list, boolean fromFlow) {
        final int code = result.getResponseCode();
        if (fromFlow) {
            synchronized (lock) {
                flow = code == BillingClient.BillingResponseCode.OK ? "done"
                     : code == BillingClient.BillingResponseCode.USER_CANCELED ? "cancelled" : "error";
                if (code != BillingClient.BillingResponseCode.OK) error = shortText(result);
            }
            // (a purchase window's list holds only what it bought: the full answer comes from the query)
            refresh();
            return;
        }
        if (code != BillingClient.BillingResponseCode.OK || list == null) {
            synchronized (lock) { purchases = "error"; error = shortText(result); ++gen; }
            return;
        }
        boolean isMember = false, isRenewing = false, isPending = false;
        String product = "";
        for (Purchase p : list) {
            final String id = ourProduct(p);
            if (id == null) continue; // (not ours, or its signature doesn't check out)
            if (p.getPurchaseState() == Purchase.PurchaseState.PENDING) {
                isPending = true;
                continue;
            }
            if (p.getPurchaseState() != Purchase.PurchaseState.PURCHASED) continue;
            if (!isMember || p.isAutoRenewing()) {
                isMember = true;
                isRenewing = p.isAutoRenewing();
                product = id;
            }
            if (!p.isAcknowledged()) acknowledge(p);
        }
        synchronized (lock) {
            purchases = "ok";
            ++gen;
            member = isMember;
            renewing = isRenewing;
            pending = isPending && !isMember;
            memberProduct = product;
        }
    }

    // The product id when the purchase is one of our two and genuinely from Play for this app; else null.
    private static String ourProduct(Purchase p) {
        final PublicKey k;
        synchronized (lock) { k = key; }
        if (k == null) return null; // fail closed: a build without the licence key counts nothing
        try {
            final String json = p.getOriginalJson();
            Signature s = Signature.getInstance("SHA1withRSA");
            s.initVerify(k);
            s.update(json.getBytes(StandardCharsets.UTF_8));
            if (!s.verify(Base64.decode(p.getSignature(), Base64.DEFAULT))) return null;
            JSONObject o = new JSONObject(json);
            if (!packageName.equals(o.optString("packageName"))) return null;
            final List<String> products = p.getProducts();
            if (products.size() != 1) return null;
            final String id = products.get(0);
            return MONTHLY.equals(id) || YEARLY.equals(id) ? id : null;
        } catch (Exception e) {
            return null;
        }
    }

    private static void acknowledge(Purchase p) {
        final BillingClient c;
        synchronized (lock) { c = client; }
        if (c == null) return;
        c.acknowledgePurchase(AcknowledgePurchaseParams.newBuilder().setPurchaseToken(p.getPurchaseToken()).build(), r -> {
            if (r.getResponseCode() != BillingClient.BillingResponseCode.OK) synchronized (lock) { error = shortText(r); }
        });
    }

    private static PublicKey licenceKey(String base64) {
        if (base64 == null || base64.trim().isEmpty()) return null;
        try {
            byte[] der = Base64.decode(base64.trim(), Base64.DEFAULT);
            return KeyFactory.getInstance("RSA").generatePublic(new X509EncodedKeySpec(der));
        } catch (Exception e) {
            return null;
        }
    }

    // Play's response as a short line for the window's small print (the code's name and Play's debug message, cut).
    private static String shortText(BillingResult r) {
        String m = r.getDebugMessage();
        String t = "Play billing " + r.getResponseCode() + (m == null || m.isEmpty() ? "" : ": " + m);
        t = t.replace('\n', ' ').replace('\r', ' ');
        return t.length() > 40 ? t.substring(0, 40) : t;
    }

    private static String clean(String v) {
        if (v == null) return "";
        v = v.replace('\n', ' ').replace('\r', ' ');
        return v.length() > 40 ? v.substring(0, 40) : v;
    }

    // The snapshot core/StoreMembership.h reads ("sfstore 1", then key=value lines).
    public static String state() {
        synchronized (lock) {
            StringBuilder b = new StringBuilder("sfstore 1\n");
            b.append("billing=").append(billing).append('\n');
            b.append("purchases=").append(purchases).append('\n');
            b.append("gen=").append(gen).append('\n');
            b.append("member=").append(member ? "1" : "0").append('\n');
            if (member) b.append("product=").append(memberProduct).append('\n');
            b.append("renewing=").append(renewing ? "1" : "0").append('\n');
            b.append("pending=").append(pending ? "1" : "0").append('\n');
            b.append("price.monthly=").append(clean(prices.get(MONTHLY))).append('\n');
            b.append("price.yearly=").append(clean(prices.get(YEARLY))).append('\n');
            b.append("trial.monthly=").append(clean(trials.get(MONTHLY))).append('\n');
            b.append("trial.yearly=").append(clean(trials.get(YEARLY))).append('\n');
            b.append("flow=").append(flow).append('\n');
            if (keyMissing) b.append("key=missing\n");
            b.append("error=").append(clean(error)).append('\n');
            return b.toString();
        }
    }
}
