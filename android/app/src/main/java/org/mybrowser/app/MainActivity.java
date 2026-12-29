package org.mybrowser.app;

import android.app.*;
import android.content.*;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.os.*;
import android.text.InputType;
import android.view.*;
import android.view.inputmethod.*;
import android.webkit.*;
import android.widget.*;
import org.json.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;

public class MainActivity extends Activity {
    static {System.loadLibrary("browser");}
    private static native byte[] request(int op,byte[] a,byte[] b,byte[] c);
    static String core(int op,String... args){
        byte[][] data=new byte[3][];
        for(int i=0;i<args.length;i++)data[i]=args[i].getBytes(StandardCharsets.UTF_8);
        return new String(request(op,data[0],data[1],data[2]),StandardCharsets.UTF_8);
    }
    private SharedPreferences prefs;
    private final ExecutorService io=Executors.newSingleThreadExecutor();
    private String config;
    private WebView web;
    private EditText address;
    private TextView heading,tabs,mark;
    private FrameLayout canvas;
    private final List<WebView> views=new ArrayList<>();
    private boolean busy;
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private void note(String text){Toast.makeText(this,text,Toast.LENGTH_LONG).show();}
    private LinearLayout row(int orientation){
        LinearLayout l=new LinearLayout(this);l.setOrientation(orientation);
        l.setGravity(Gravity.CENTER_VERTICAL);return l;
    }
    private TextView button(LinearLayout l,String name,String label,View.OnClickListener action){
        TextView t=new TextView(this);t.setText(name);t.setContentDescription(label);
        t.setTextColor(0xff145e61);t.setTextSize(21);t.setGravity(Gravity.CENTER);
        t.setBackgroundResource(android.R.drawable.list_selector_background);
        t.setOnClickListener(action);l.addView(t,new LinearLayout.LayoutParams(0,dp(50),1));return t;
    }
    private JSONObject settings(){
        try{return new JSONObject(config);}catch(Exception ex){throw new IllegalStateException(ex);}
    }
    private void applySettings(WebView w){
        JSONObject c=settings();
        w.getSettings().setJavaScriptEnabled(c.optBoolean("javascript"));
        w.getSettings().setTextZoom(c.optInt("zoom",100));
    }
    private void apply(String data)throws Exception{
        String s=core(2,data);
        if(!prefs.edit().putString("config",s).commit()) throw new IOException("配置写入失败");
        config=s;
        for(WebView w:views)applySettings(w);
        refresh();
    }
    private void refresh(){
        if(web==null)return;
        String url=web.getUrl();
        if(!address.hasFocus()&&url!=null)address.setText(url);
        heading.setText("My New Browser  "+core(0)+"   ·   "+(web.getTitle()==null?"":web.getTitle()));
        tabs.setText(String.valueOf(views.size()));
        JSONArray list=settings().optJSONArray("bookmarks");
        boolean saved=false;
        for(int i=0;i<list.length();i++)if(list.optString(i).equals(url))saved=true;
        mark.setText(saved?"★":"☆");
    }
    private void select(WebView w){
        if(web!=null)web.onPause();
        canvas.removeAllViews();web=w;canvas.addView(w);w.onResume();
        address.clearFocus();w.requestFocus();refresh();
    }
    private void open(String url){
        if(views.size()>=24){note("请先关闭部分标签");return;}
        WebView w=new WebView(this);views.add(w);
        WebSettings s=w.getSettings();
        s.setAllowFileAccess(false);s.setAllowContentAccess(false);
        s.setDomStorageEnabled(true);s.setBuiltInZoomControls(true);s.setDisplayZoomControls(false);
        s.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        applySettings(w);
        w.setWebViewClient(new WebViewClient(){
            @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest r){
                String scheme=r.getUrl().getScheme();
                return !"https".equals(scheme)&&!"http".equals(scheme);
            }
            @Override public void onPageStarted(WebView v,String u,Bitmap icon){if(v==web)refresh();}
            @Override public void onPageFinished(WebView v,String u){if(v==web)refresh();}
        });
        w.setWebChromeClient(new WebChromeClient(){
            @Override public void onReceivedTitle(WebView v,String title){if(v==web)refresh();}
        });
        select(w);w.loadUrl(url);
    }
    private void selectTab(){
        String[] labels=new String[views.size()+1];
        for(int i=0;i<views.size();i++){
            WebView v=views.get(i);
            labels[i]=(v==web?"●  ":"")+(v.getTitle()==null?v.getUrl():v.getTitle());
        }
        labels[views.size()]="关闭当前标签";
        new AlertDialog.Builder(this).setTitle("标签页").setItems(labels,(d,i)->{
            if(i<views.size()){select(views.get(i));return;}
            WebView old=web;views.remove(old);canvas.removeAllViews();web=null;
            old.destroy();
            if(views.isEmpty())open(settings().optString("home"));else select(views.get(views.size()-1));
        }).show();
    }
    private void document(boolean importing){
        Intent intent=new Intent(importing?Intent.ACTION_OPEN_DOCUMENT:Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);intent.setType("application/json");
        if(!importing)intent.putExtra(Intent.EXTRA_TITLE,"mybrowser.json");
        startActivityForResult(intent,importing?1:2);
    }
    @Override protected void onActivityResult(int code,int result,Intent intent){
        super.onActivityResult(code,result,intent);
        if(result!=RESULT_OK||intent==null||intent.getData()==null||busy)return;
        final String data=config;busy=true;
        io.execute(()->{
            try{
                if(code==1){
                    String next=core(2,Dav.read(getContentResolver().openInputStream(intent.getData())));
                    runOnUiThread(()->{try{apply(next);note("配置已导入");}catch(Exception e){note(e.getMessage());}});
                }else{
                    try(OutputStream stream=getContentResolver().openOutputStream(intent.getData(),"wt")){
                        if(stream==null)throw new IOException();
                        stream.write(data.getBytes(StandardCharsets.UTF_8));
                    }
                    runOnUiThread(()->note("配置已导出"));
                }
            }catch(Exception ex){runOnUiThread(()->note("文件操作失败，请检查配置和权限"));}
            finally {runOnUiThread(()->busy=false);}
        });
    }
    private void dav(int mode){
        LinearLayout body=row(LinearLayout.VERTICAL);
        body.setPadding(dp(22),dp(6),dp(22),0);
        EditText url=new EditText(this),user=new EditText(this),pass=new EditText(this);
        for(EditText t:new EditText[]{url,user,pass}){t.setSingleLine();body.addView(t);}
        url.setHint("https://…/browser.json");url.setText(prefs.getString("dav",""));
        user.setHint("用户名");pass.setHint("应用密码（不保存）");
        pass.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);
        String title=mode==5?"WebDAV 双向同步":mode==6?"用远端替换本机配置":"用本机替换远端配置";
        new AlertDialog.Builder(this).setTitle(title).setView(body).setNegativeButton("取消",null)
            .setPositiveButton("确认",(dialog,which)->{
                String endpoint=url.getText().toString().trim(),username=user.getText().toString();
                String password=pass.getText().toString(),local=config;
                String base=endpoint.equals(prefs.getString("dav",""))?prefs.getString("base",""):"";
                busy=true;
                io.execute(()->{
                    try {
                        String reply=new Dav(endpoint,username,password).sync(mode,local,base);
                        runOnUiThread(()->{
                            try {
                                if(!config.equals(local))throw new IOException("本地配置已改变");
                                String next=reply.substring(reply.indexOf('\n')+1);
                                apply(next);
                                prefs.edit().putString("dav",endpoint).putString("base",next).apply();
                                note("WebDAV · "+reply.substring(0,reply.indexOf('\n')));
                            }catch(Exception e){note(e.getMessage());}
                        });
                    }catch(Exception e){runOnUiThread(()->note("同步失败 · "+e.getMessage()));}
                    finally{runOnUiThread(()->busy=false);}
                });
            }).show();
    }
    private void showEngine(){
        android.content.pm.PackageInfo provider=WebView.getCurrentWebViewPackage();
        String detail=provider==null?"系统未返回提供程序信息":
            provider.packageName+"\n版本 "+provider.versionName;
        new AlertDialog.Builder(this).setTitle("浏览器内核")
            .setMessage("Android 系统 WebView\n"+detail+
                "\n\n网页由设备的 WebView 组件渲染。APK 不内置独立的 Chromium，内核版本随系统组件更新。")
            .setPositiveButton("知道了",null).show();
    }
    private void menu(){
        if(busy){note("正在处理配置");return;}
        JSONObject c=settings();
        JSONArray list=c.optJSONArray("bookmarks");
        String[] labels={"打开首页","设为首页","刷新","导入配置","导出配置","WebDAV 同步","从远端拉取","推送至远端",
            c.optBoolean("javascript")?"关闭 JavaScript":"开启 JavaScript","放大文字","缩小文字"};
        ArrayList<String> items=new ArrayList<>(Arrays.asList(labels));
        for(int i=0;i<list.length();i++)items.add(list.optString(i));
        new AlertDialog.Builder(this).setTitle("设置与书签")
            .setNeutralButton("浏览器内核",(d,i)->showEngine())
            .setItems(items.toArray(new String[0]),(d,i)->{
            try{
                switch(i){
                case 0:web.loadUrl(c.getString("home"));break;
                case 1:apply(c.put("home",web.getUrl()).toString());note("首页已更新");break;
                case 2:web.reload();break;
                case 3:case 4:document(i==3);break;
                case 5:case 6:case 7:dav(i);break;
                case 8:apply(c.put("javascript",!c.getBoolean("javascript")).toString());web.reload();break;
                case 9:case 10:apply(c.put("zoom",Math.min(200,Math.max(50,c.getInt("zoom")+(i==9?10:-10)))).toString());break;
                default:web.loadUrl(items.get(i));
                }
            }catch(Exception e){note("无法应用配置");}
        }).show();
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        prefs=getSharedPreferences("browser",MODE_PRIVATE);
        config=core(2,prefs.getString("config",core(1)));
        LinearLayout base=row(LinearLayout.VERTICAL);base.setBackgroundColor(0xffeff6f5);
        base.setOnApplyWindowInsetsListener((v,insets)->{
            v.setPadding(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());return insets;
        });
        heading=new TextView(this);heading.setSingleLine();heading.setTextSize(13);
        heading.setTextColor(0xff275557);heading.setPadding(dp(16),dp(8),dp(12),dp(6));base.addView(heading);
        address=new EditText(this);address.setSingleLine();address.setSelectAllOnFocus(true);
        address.setHint("搜索或输入网址");address.setTextSize(16);address.setPadding(dp(14),0,dp(14),0);
        address.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_URI);
        address.setImeOptions(EditorInfo.IME_ACTION_GO);
        GradientDrawable bg=new GradientDrawable();bg.setColor(Color.WHITE);bg.setCornerRadius(dp(22));address.setBackground(bg);
        LinearLayout.LayoutParams urlParams=new LinearLayout.LayoutParams(-1,dp(44));
        urlParams.setMargins(dp(10),0,dp(10),dp(8));base.addView(address,urlParams);
        address.setOnEditorActionListener((v,action,event)->{
            if(action!=EditorInfo.IME_ACTION_GO && (event==null||event.getKeyCode()!=KeyEvent.KEYCODE_ENTER))return false;
            try{
                web.loadUrl(core(3,address.getText().toString().trim()));address.clearFocus();web.requestFocus();
                getSystemService(InputMethodManager.class).hideSoftInputFromWindow(address.getWindowToken(),0);
            }catch(Exception e){note("请输入有效网址");}
            return true;
        });
        canvas=new FrameLayout(this);base.addView(canvas,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout nav=row(LinearLayout.HORIZONTAL);base.addView(nav,new LinearLayout.LayoutParams(-1,dp(52)));
        button(nav,"←","后退",v->{if(web.canGoBack())web.goBack();});
        button(nav,"→","前进",v->{if(web.canGoForward())web.goForward();});
        mark=button(nav,"☆","收藏",v->{if(!busy&&web.getUrl()!=null)try{apply(core(4,config,web.getUrl()));}catch(Exception e){note("无法收藏");}});
        button(nav,"＋","新标签",v->open(settings().optString("home")));
        tabs=button(nav,"1","标签页",v->selectTab());button(nav,"☰","菜单",v->menu());
        setContentView(base);open(settings().optString("home"));
    }
    @Override public void onBackPressed(){if(web!=null&&web.canGoBack())web.goBack();else super.onBackPressed();}
    @Override protected void onPause(){if(web!=null)web.onPause();super.onPause();}
    @Override protected void onResume(){super.onResume();if(web!=null)web.onResume();}
    @Override protected void onDestroy(){
        io.shutdown();canvas.removeAllViews();
        for(WebView w:views)w.destroy();views.clear();web=null;super.onDestroy();
    }
}
