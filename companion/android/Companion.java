package local.couch.companion;

import android.app.Activity;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.WindowInsets;
import android.webkit.*;
import android.widget.*;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.util.Collections;

/** Single-origin client. No JavaScript bridge, file URLs or browser intents. */
public final class Companion extends Activity {
    private static final String LOCAL = "https://preview.invalid";
    private static final String HOME = LOCAL + "/connect.html";
    private static final String PREVIEW = LOCAL + "/?demo=1";
    private static final int NAVY = Color.rgb(41,38,62);
    private static final String LAST_PC = "last-pc";
    private WebView web;
    private volatile String origin = LOCAL;
    private boolean choosing = true;
    private final Runnable timedOut = () -> {
        if (choosing || LOCAL.equals(origin)) return;
        Toast.makeText(this, "Check the PC address and home Wi-Fi, then try again.", Toast.LENGTH_LONG).show();
        choose();
    };

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        FrameLayout shell = new FrameLayout(this);
        shell.setBackgroundColor(NAVY);
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            shell.setOnApplyWindowInsetsListener((v, insets) -> {
                android.graphics.Insets edges = insets.getInsets(WindowInsets.Type.systemBars()
                    | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
                v.setPadding(edges.left, edges.top, edges.right, edges.bottom);
                return WindowInsets.CONSUMED;
            });
        }
        web = new WebView(this);
        web.setBackgroundColor(NAVY);
        WebSettings settings = web.getSettings();
        settings.setUserAgentString(settings.getUserAgentString() + " CouchCompanion/2.0.0-alpha.21");
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        settings.setCacheMode(WebSettings.LOAD_NO_CACHE);
        web.setWebViewClient(new Client());
        shell.addView(web, new FrameLayout.LayoutParams(-1,-1));
        setContentView(shell);
        if (Build.VERSION.SDK_INT >= 33)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0, this::back);
        choose();
    }

    private void choose() {
        choosing = true;
        web.removeCallbacks(timedOut);
        web.stopLoading();
        origin = LOCAL;
        web.loadUrl(HOME);
    }
    private void open(String address) {
        choosing = false;
        origin = address;
        if (!LOCAL.equals(address)) web.postDelayed(timedOut, 8000);
        web.loadUrl(address.equals(LOCAL) ? PREVIEW : address + "/");
    }
    private void scan() {
        if (!choosing || !HOME.equals(web.getUrl())) return;
        if (checkSelfPermission(android.Manifest.permission.CAMERA) != 0)
            requestPermissions(new String[]{android.Manifest.permission.CAMERA}, 21);
        else startActivityForResult(new android.content.Intent(this, Scanner.class), 22);
    }
    @Override public void onRequestPermissionsResult(int code,String[] permissions,int[] grants) {
        super.onRequestPermissionsResult(code,permissions,grants);
        if (code!=21) return;
        if (grants.length==1 && grants[0]==0) scan();
        else Toast.makeText(this,"Camera off. Use Enter address or scan with your phone camera.",Toast.LENGTH_LONG).show();
    }
    @Override protected void onActivityResult(int request,int result,android.content.Intent data) {
        super.onActivityResult(request,result,data);
        if (request!=22 || result!=RESULT_OK || data==null || !choosing) return;
        String invite=HomeAddress.invite(data.getStringExtra("invite"));
        if (invite==null) return;
        choosing=false;
        origin=invite.substring(0,invite.indexOf("/#"));
        web.postDelayed(timedOut,8000);
        web.loadUrl(invite);
    }
    private void back() {
        if (choosing) { finish(); return; }
        web.evaluateJavascript("(function(){"
            + "if(typeof window.companionBack==='function')return window.companionBack();"
            + "let el=document.querySelector('dialog[open] [data-act=dismiss]');"
            + "if(!el)el=document.querySelector('[data-act=phoneView]');"
            + "if(!el && document.querySelector('nav button.active:not(:first-child)'))"
            + "  el=document.querySelector('nav button:first-child');"
            + "if(el){el.click();return true}return false})()",
            handled -> { if (!choosing && !"true".equals(handled)) choose(); });
    }
    @Override public void onBackPressed() { back(); }
    @Override protected void onPause() { web.onPause(); super.onPause(); }
    @Override protected void onResume() { super.onResume(); web.onResume(); }
    @Override protected void onDestroy() {
        web.removeCallbacks(timedOut);
        web.stopLoading();
        web.destroy();
        super.onDestroy();
    }

    private static WebResourceResponse denied() {
        return new WebResourceResponse("text/plain","utf-8",403,"Denied",
            Collections.emptyMap(), new ByteArrayInputStream(new byte[0]));
    }

    private final class Client extends WebViewClient {
        @Override public boolean shouldOverrideUrlLoading(WebView w, WebResourceRequest req) {
            if (!req.isForMainFrame() || req.isRedirect()) return true;
            String target = req.getUrl().toString();
            if (!choosing && HOME.equals(target)) { choose(); return true; }
            if (choosing && HOME.equals(w.getUrl())) {
                if (target.equals(LOCAL + "/scan") && req.hasGesture()) { scan(); return true; }
                if (target.startsWith(LOCAL + "/choose?")) {
                    String address = HomeAddress.origin(req.getUrl().getQueryParameter("pc"));
                    if (address != null) open(address);
                    else Toast.makeText(Companion.this,
                        "Use a private address like 192.168.1.23:4173.", Toast.LENGTH_LONG).show();
                    return true;
                }
                if (target.equals(PREVIEW)) {
                    open(LOCAL);
                    return true;
                }
            }
            return !(target.equals(origin+"/") || target.equals(PREVIEW) && origin.equals(LOCAL));
        }

        @Override public WebResourceResponse shouldInterceptRequest(WebView w, WebResourceRequest req) {
            Uri url = req.getUrl();
            String active = origin;
            if (!url.toString().startsWith(active + "/")) return denied();
            if (!active.equals(LOCAL)) return null;
            String path = url.getPath();
            if ("/".equals(path)) path="/index.html";
            if (path == null || !path.matches("/[A-Za-z0-9_./-]+") || path.contains("..")) return denied();
            String mime;
            if (path.endsWith(".html")) mime="text/html";
            else if (path.endsWith(".js") || path.endsWith(".mjs")) mime="text/javascript";
            else if (path.endsWith(".css")) mime="text/css";
            else if (path.endsWith(".svg")) mime="image/svg+xml";
            else if (path.endsWith(".woff2")) mime="font/woff2";
            else return denied();
            try {
                return new WebResourceResponse(mime, mime.equals("font/woff2") ? null : "utf-8",
                    getAssets().open(path.substring(1)));
            } catch (IOException absent) { return denied(); }
        }

        @Override public void onReceivedError(WebView w, WebResourceRequest req, WebResourceError error) {
            if (!choosing && req.isForMainFrame() && !origin.equals(LOCAL)
                    && req.getUrl().toString().startsWith(origin+"/")) {
                Toast.makeText(Companion.this,
                    "Check the address and Wi-Fi, then start sharing on the PC.", Toast.LENGTH_LONG).show();
                choose();
            }
        }
        @Override public void onPageFinished(WebView w, String url) {
            if (!choosing && !LOCAL.equals(origin) && w.getUrl()!=null &&
                    w.getUrl().startsWith(origin+"/") && url.startsWith(origin+"/")) {
                web.removeCallbacks(timedOut);
                w.clearHistory();
                if ("Forager Couch · Companion".equals(w.getTitle()))
                    getPreferences(MODE_PRIVATE).edit().putString(LAST_PC,
                        origin + (Uri.parse(origin).getPort()==-1 ? ":80" : "")).apply();
                return;
            }
            if (!url.equals(w.getUrl())) return;
            w.clearHistory();
            if (choosing && HOME.equals(url)) {
                String saved = HomeAddress.origin(getPreferences(MODE_PRIVATE).getString(LAST_PC, null));
                if (saved != null) {
                    // Parsed IPv4 only. Never save a pairing code, player or token here.
                    String pc = Uri.parse(saved).getAuthority();
                    if (pc.indexOf(':') < 0) pc += ":80";
                    w.evaluateJavascript("(function(){let field=document.getElementById('pc');"
                        + "if(field&&!field.value){field.value='" + pc + "';"
                        + "document.getElementById('recent').hidden=false;}})()", null);
                }

            }
        }
    }
}
