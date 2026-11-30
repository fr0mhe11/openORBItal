package io.github.openorbital;

import android.app.Activity;
import android.app.Dialog;
import android.content.res.Configuration;
import android.graphics.Color;
import android.graphics.Insets;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.net.http.SslError;
import android.os.Build;
import android.os.Message;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.webkit.CookieManager;
import android.webkit.PermissionRequest;
import android.webkit.SslErrorHandler;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebStorage;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Full-screen Android WebView dialog for official orbi.kr social/web login.
 *
 * Security & privacy invariants:
 * - Clears all WebView cookies/storage/cache before opening AND immediately on close.
 * - Reads only cookies scoped to https://orbi.kr/ (including HttpOnly); third-party
 *   social provider cookies (Apple/Kakao/Naver/Google) are never exported.
 * - Shows a read-only sanitized address bar (scheme://host/path without query/fragment).
 * - Blocks non-HTTPS schemes (kakaotalk:, intent:, file:, http:), SSL errors, file uploads,
 *   downloads, and WebRTC/camera/mic permissions.
 * - Supports stacked OAuth popup WebViews (onCreateWindow / onCloseWindow) so both
 *   window.opener popups and full-page redirects work cleanly.
 */
final class WebLoginDialog extends Dialog {
    interface ResultCallback {
        void onCookies(String cookieHeader);
        void onCancelled();
    }

    private static final String TEXT_GUIDE =
        "로그인을 마치고 orbi.kr 화면이 열리면 [세션 적용]을 누르세요.";
    private static final String TEXT_GOOGLE_WARNING =
        "Google 계정은 정책상 내장 브라우저 로그인이 제한될 수 있습니다. 진행되지 않으면 다른 로그인 수단을 이용해 주세요.";
    private static final String TEXT_FACEBOOK_WARNING =
        "Facebook 계정은 내장 브라우저 로그인이 제한될 수 있습니다. 진행되지 않으면 다른 로그인 수단을 이용해 주세요.";
    private static final String TEXT_EXTERNAL_SCHEME =
        "외부 앱 전환은 허용되지 않습니다. 현재 창에서 웹 계정으로 직접 로그인해 주세요.";
    private static final String TEXT_NO_SESSION =
        "orbi.kr 세션 쿠키가 아직 확인되지 않았습니다. 로그인 완료 후 다시 시도해 주세요.";
    private static final String TEXT_CERT_ERROR =
        "TLS 인증서 검증에 실패해 연결을 중단했습니다.";

    private final Activity mActivity;
    private final String mEntryUrl;
    private final ResultCallback mCallback;
    private final boolean mDarkMode;

    private final List<WebView> mWebStack = new ArrayList<>();
    private FrameLayout mWebContainer;
    private Button mBackButton;
    private TextView mAddressBar;
    private ProgressBar mProgressBar;
    private TextView mStatusLabel;
    private Button mDoneButton;

    private boolean mDisposed = false;
    private boolean mCallbackSent = false;

    WebLoginDialog(Activity activity, String entryUrl, ResultCallback callback) {
        super(activity, resolveTheme(activity));
        mActivity = activity;
        mEntryUrl = entryUrl;
        mCallback = callback;
        mDarkMode = isNightMode(activity);

        requestWindowFeature(Window.FEATURE_NO_TITLE);
        setCancelable(true);
        setCanceledOnTouchOutside(false);

        WebView.setWebContentsDebuggingEnabled(false);

        setContentView(buildLayout());

        Window window = getWindow();
        if (window != null) {
            window.setLayout(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
            );
            window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }

        setOnDismissListener(dialog -> {
            cleanupBrowser();
            if (!mCallbackSent) {
                mCallbackSent = true;
                mCallback.onCancelled();
            }
        });

        startCleanSession();
    }

    private static boolean isNightMode(Activity activity) {
        int mask = activity.getResources().getConfiguration().uiMode
            & Configuration.UI_MODE_NIGHT_MASK;
        return mask == Configuration.UI_MODE_NIGHT_YES;
    }

    private static int resolveTheme(Activity activity) {
        return isNightMode(activity)
            ? android.R.style.Theme_Material_NoActionBar
            : android.R.style.Theme_Material_Light_NoActionBar;
    }

    private int dp(int value) {
        return Math.round(TypedValue.applyDimension(
            TypedValue.COMPLEX_UNIT_DIP,
            value,
            mActivity.getResources().getDisplayMetrics()
        ));
    }

    private View buildLayout() {
        final int bgColor = mDarkMode ? Color.parseColor("#1B1E20") : Color.parseColor("#FFFFFF");
        final int barColor = mDarkMode ? Color.parseColor("#232629") : Color.parseColor("#F4F5F7");
        final int borderColor = mDarkMode ? Color.parseColor("#383D42") : Color.parseColor("#D8DDE3");
        final int textColor = mDarkMode ? Color.parseColor("#EFF0F1") : Color.parseColor("#1F2328");
        final int subTextColor = mDarkMode ? Color.parseColor("#A5ADB5") : Color.parseColor("#57606A");
        final int accentColor = Color.parseColor("#3DAEE9");

        LinearLayout root = new LinearLayout(mActivity);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(barColor);
        root.setLayoutParams(new ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.MATCH_PARENT
        ));
        root.setFitsSystemWindows(false);
        root.setOnApplyWindowInsetsListener((view, insets) -> {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                Insets bars = insets.getInsets(
                    WindowInsets.Type.systemBars()
                        | WindowInsets.Type.displayCutout()
                        | WindowInsets.Type.ime()
                );
                view.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            } else {
                view.setPadding(
                    insets.getSystemWindowInsetLeft(),
                    insets.getSystemWindowInsetTop(),
                    insets.getSystemWindowInsetRight(),
                    insets.getSystemWindowInsetBottom()
                );
            }
            return insets;
        });

        // Top address bar
        LinearLayout topBar = new LinearLayout(mActivity);
        topBar.setOrientation(LinearLayout.HORIZONTAL);
        topBar.setGravity(Gravity.CENTER_VERTICAL);
        topBar.setBackgroundColor(barColor);
        topBar.setPadding(dp(8), dp(8), dp(8), dp(8));

        mBackButton = createBarButton("←", textColor, Color.TRANSPARENT);
        mBackButton.setEnabled(false);
        mBackButton.setAlpha(0.4f);
        mBackButton.setOnClickListener(v -> handleBackAction());
        topBar.addView(mBackButton, new LinearLayout.LayoutParams(dp(40), dp(36)));

        mAddressBar = new TextView(mActivity);
        mAddressBar.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        mAddressBar.setTextColor(textColor);
        mAddressBar.setSingleLine(true);
        mAddressBar.setEllipsize(TextUtils.TruncateAt.END);
        mAddressBar.setPadding(dp(10), dp(7), dp(10), dp(7));
        GradientDrawable addrBg = new GradientDrawable();
        addrBg.setColor(bgColor);
        addrBg.setCornerRadius(dp(8));
        addrBg.setStroke(dp(1), borderColor);
        mAddressBar.setBackground(addrBg);
        LinearLayout.LayoutParams addrLp = new LinearLayout.LayoutParams(
            0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f);
        addrLp.setMargins(dp(6), 0, dp(6), 0);
        topBar.addView(mAddressBar, addrLp);

        Button closeBtn = createBarButton("닫기", textColor, Color.TRANSPARENT);
        closeBtn.setOnClickListener(v -> cancel());
        topBar.addView(closeBtn, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, dp(36)));

        root.addView(topBar, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        // Thin load progress bar
        mProgressBar = new ProgressBar(mActivity, null, android.R.attr.progressBarStyleHorizontal);
        mProgressBar.setMax(100);
        mProgressBar.setVisibility(View.GONE);
        root.addView(mProgressBar, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(3)));

        // WebView container (supports stacked OAuth popups)
        mWebContainer = new FrameLayout(mActivity);
        LinearLayout.LayoutParams webLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, 0, 1.0f);
        root.addView(mWebContainer, webLp);

        // Divider
        View divider = new View(mActivity);
        divider.setBackgroundColor(borderColor);
        root.addView(divider, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(1)));

        // Bottom status + [로그인 완료] button
        LinearLayout bottomBar = new LinearLayout(mActivity);
        bottomBar.setOrientation(LinearLayout.HORIZONTAL);
        bottomBar.setGravity(Gravity.CENTER_VERTICAL);
        bottomBar.setBackgroundColor(barColor);
        bottomBar.setPadding(dp(12), dp(10), dp(12), dp(10));

        mStatusLabel = new TextView(mActivity);
        mStatusLabel.setText(TEXT_GUIDE);
        mStatusLabel.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        mStatusLabel.setTextColor(subTextColor);
        LinearLayout.LayoutParams statusLp = new LinearLayout.LayoutParams(
            0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f);
        statusLp.setMarginEnd(dp(8));
        bottomBar.addView(mStatusLabel, statusLp);

        mDoneButton = createBarButton("세션 적용", Color.WHITE, accentColor);
        mDoneButton.setTypeface(Typeface.DEFAULT_BOLD);
        mDoneButton.setVisibility(View.GONE);
        mDoneButton.setOnClickListener(v -> onDoneClicked());
        bottomBar.addView(mDoneButton, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, dp(40)));

        root.addView(bottomBar, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        return root;
    }

    private Button createBarButton(String label, int fgColor, int bgColor) {
        Button btn = new Button(mActivity);
        btn.setText(label);
        btn.setAllCaps(false);
        btn.setTextColor(fgColor);
        btn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        btn.setMinWidth(0);
        btn.setMinimumWidth(0);
        btn.setMinHeight(0);
        btn.setMinimumHeight(0);
        btn.setPadding(dp(12), dp(4), dp(12), dp(4));
        if (bgColor != Color.TRANSPARENT) {
            GradientDrawable bg = new GradientDrawable();
            bg.setColor(bgColor);
            bg.setCornerRadius(dp(8));
            btn.setBackground(bg);
        } else {
            btn.setBackgroundColor(Color.TRANSPARENT);
        }
        return btn;
    }

    private void startCleanSession() {
        CookieManager cm = CookieManager.getInstance();
        cm.setAcceptCookie(true);
        WebStorage.getInstance().deleteAllData();
        cm.removeAllCookies(ignored -> {
            if (mDisposed) {
                return;
            }
            cm.flush();
            WebView mainView = createConfiguredWebView(/*isPopup=*/false);
            pushWebView(mainView);
            mainView.loadUrl(mEntryUrl);
        });
    }

    private WebView createConfiguredWebView(boolean isPopup) {
        WebView webView = new WebView(mActivity);
        webView.setLayoutParams(new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.MATCH_PARENT
        ));

        WebSettings settings = webView.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setSupportMultipleWindows(true);
        settings.setJavaScriptCanOpenWindowsAutomatically(true);
        settings.setCacheMode(WebSettings.LOAD_NO_CACHE);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setGeolocationEnabled(false);
        settings.setSaveFormData(false);
        settings.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);

        CookieManager.getInstance().setAcceptThirdPartyCookies(webView, true);

        // Disable downloads completely.
        webView.setDownloadListener((url, userAgent, contentDisposition, mimetype, contentLength) -> {});

        webView.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                Uri uri = request != null ? request.getUrl() : null;
                if (uri == null) {
                    return true;
                }
                String scheme = uri.getScheme() != null
                    ? uri.getScheme().toLowerCase(Locale.ROOT)
                    : "";
                if ("https".equals(scheme)) {
                    return false; // Allow WebView to navigate normally
                }
                if (!request.isForMainFrame()
                    && ("about".equals(scheme) || "data".equals(scheme) || "blob".equals(scheme))) {
                    return false;
                }
                if ("about".equals(scheme) && "about:blank".equals(uri.toString())) {
                    return false;
                }
                // Block kakaotalk:, naversearchapp:, intent:, fb:, market:, file:, http:, etc.
                if (request.isForMainFrame()
                    && !scheme.isEmpty()
                    && !"http".equals(scheme)
                    && !"file".equals(scheme)) {
                    mStatusLabel.setText(TEXT_EXTERNAL_SCHEME);
                }
                return true;
            }

            @Override
            public void onPageStarted(WebView view, String url, android.graphics.Bitmap favicon) {
                super.onPageStarted(view, url, favicon);
                if (view == activeWebView()) {
                    onActiveUrlChanged(url);
                }
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                super.onPageFinished(view, url);
                if (view == activeWebView()) {
                    onActiveUrlChanged(url);
                }
            }

            @Override
            public void doUpdateVisitedHistory(WebView view, String url, boolean isReload) {
                super.doUpdateVisitedHistory(view, url, isReload);
                if (view == activeWebView()) {
                    onActiveUrlChanged(url);
                }
            }

            @Override
            public void onReceivedSslError(WebView view, SslErrorHandler handler, SslError error) {
                handler.cancel();
                mStatusLabel.setText(TEXT_CERT_ERROR);
            }
        });

        webView.setWebChromeClient(new WebChromeClient() {
            @Override
            public void onProgressChanged(WebView view, int newProgress) {
                if (view != activeWebView()) {
                    return;
                }
                if (newProgress >= 100) {
                    mProgressBar.setVisibility(View.GONE);
                } else {
                    mProgressBar.setVisibility(View.VISIBLE);
                    mProgressBar.setProgress(newProgress);
                }
            }

            @Override
            public boolean onCreateWindow(
                WebView view,
                boolean isDialog,
                boolean isUserGesture,
                Message resultMsg
            ) {
                if (mDisposed || resultMsg == null || !(resultMsg.obj instanceof WebView.WebViewTransport)) {
                    return false;
                }
                WebView popup = createConfiguredWebView(/*isPopup=*/true);
                pushWebView(popup);
                WebView.WebViewTransport transport = (WebView.WebViewTransport) resultMsg.obj;
                transport.setWebView(popup);
                resultMsg.sendToTarget();
                return true;
            }

            @Override
            public void onCloseWindow(WebView window) {
                if (isPopup) {
                    popWebView(window);
                }
            }

            @Override
            public void onPermissionRequest(PermissionRequest request) {
                if (request != null) {
                    request.deny();
                }
            }

            @Override
            public boolean onShowFileChooser(
                WebView webView,
                ValueCallback<Uri[]> filePathCallback,
                FileChooserParams fileChooserParams
            ) {
                return false;
            }
        });

        return webView;
    }

    private void pushWebView(WebView view) {
        mWebStack.add(view);
        mWebContainer.addView(view);
        updateNavigationUi();
    }

    private void popWebView(WebView view) {
        if (mDisposed || mWebStack.size() <= 1) {
            return;
        }
        int idx = mWebStack.indexOf(view);
        if (idx <= 0) {
            return;
        }
        mWebStack.remove(idx);
        mWebContainer.removeView(view);
        destroySingleWebView(view);
        WebView top = activeWebView();
        if (top != null) {
            onActiveUrlChanged(top.getUrl());
        }
    }

    private WebView activeWebView() {
        if (mWebStack.isEmpty()) {
            return null;
        }
        return mWebStack.get(mWebStack.size() - 1);
    }

    private void handleBackAction() {
        WebView top = activeWebView();
        if (top == null) {
            cancel();
            return;
        }
        if (top.canGoBack()) {
            top.goBack();
            return;
        }
        if (mWebStack.size() > 1) {
            popWebView(top);
            return;
        }
        cancel();
    }

    @Override
    public void onBackPressed() {
        handleBackAction();
    }

    private void onActiveUrlChanged(String rawUrl) {
        if (mDisposed) {
            return;
        }
        mAddressBar.setText(formatDisplayUrl(rawUrl));
        updateNavigationUi();

        String host = extractHost(rawUrl);
        if ("google.com".equals(host) || host.endsWith(".google.com")) {
            mStatusLabel.setText(TEXT_GOOGLE_WARNING);
        } else if ("facebook.com".equals(host) || host.endsWith(".facebook.com")) {
            mStatusLabel.setText(TEXT_FACEBOOK_WARNING);
        } else {
            CharSequence current = mStatusLabel.getText();
            if (TEXT_GOOGLE_WARNING.equals(current)
                || TEXT_FACEBOOK_WARNING.equals(current)
                || TEXT_EXTERNAL_SCHEME.equals(current)
                || TEXT_NO_SESSION.equals(current)) {
                mStatusLabel.setText(TEXT_GUIDE);
            }
        }
    }

    private void updateNavigationUi() {
        if (mDisposed) {
            return;
        }
        WebView top = activeWebView();
        String url = top != null ? top.getUrl() : null;
        mDoneButton.setVisibility(isOnOrbiSitePage(url) ? View.VISIBLE : View.GONE);

        boolean canGoBack = top != null && (top.canGoBack() || mWebStack.size() > 1);
        mBackButton.setEnabled(canGoBack);
        mBackButton.setAlpha(canGoBack ? 1.0f : 0.4f);
    }

    private void onDoneClicked() {
        if (mDisposed) {
            return;
        }
        WebView top = activeWebView();
        if (top == null || !isOnOrbiSitePage(top.getUrl())) {
            return;
        }

        CookieManager cm = CookieManager.getInstance();
        cm.flush();
        String cookieHeader = cm.getCookie("https://orbi.kr/");
        if (cookieHeader == null || cookieHeader.trim().isEmpty()) {
            mStatusLabel.setText(TEXT_NO_SESSION);
            return;
        }

        mCallbackSent = true;
        cleanupBrowser();
        dismiss();
        mCallback.onCookies(cookieHeader);
    }

    private static boolean isOnOrbiSitePage(String rawUrl) {
        String host = extractHost(rawUrl);
        if (host.isEmpty()) {
            return false;
        }
        if (!"orbi.kr".equals(host) && !host.endsWith(".orbi.kr")) {
            return false;
        }
        return !"login.orbi.kr".equals(host);
    }

    private static String extractHost(String rawUrl) {
        if (rawUrl == null || rawUrl.isEmpty()) {
            return "";
        }
        Uri uri = Uri.parse(rawUrl);
        String host = uri.getHost();
        return host != null ? host.toLowerCase(Locale.ROOT) : "";
    }

    private static String formatDisplayUrl(String rawUrl) {
        if (rawUrl == null || rawUrl.isEmpty()) {
            return "";
        }
        Uri uri = Uri.parse(rawUrl);
        String scheme = uri.getScheme();
        String host = uri.getHost();
        if (host == null || host.isEmpty()) {
            return scheme != null ? scheme + ":" : "";
        }
        int port = uri.getPort();
        String portStr = port != -1 ? ":" + port : "";
        String path = uri.getPath();
        if (path == null || path.isEmpty()) {
            path = "/";
        }
        return (scheme != null ? scheme : "https") + "://" + host + portStr + path;
    }

    private void destroySingleWebView(WebView view) {
        if (view == null) {
            return;
        }
        try {
            view.stopLoading();
            view.clearCache(true);
            view.clearHistory();
            view.clearFormData();
            view.loadUrl("about:blank");
            view.destroy();
        } catch (Throwable ignored) {
            // Best-effort cleanup during teardown.
        }
    }

    private void cleanupBrowser() {
        if (mDisposed) {
            return;
        }
        mDisposed = true;

        try {
            CookieManager cm = CookieManager.getInstance();
            cm.removeAllCookies(null);
            cm.flush();
            WebStorage.getInstance().deleteAllData();
        } catch (Throwable ignored) {
            // Best-effort cleanup.
        }

        List<WebView> copy = new ArrayList<>(mWebStack);
        mWebStack.clear();
        if (mWebContainer != null) {
            mWebContainer.removeAllViews();
        }
        for (WebView view : copy) {
            destroySingleWebView(view);
        }
    }
}

