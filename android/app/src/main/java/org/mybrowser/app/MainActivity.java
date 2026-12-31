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
    private String config,version;
    private JSONObject settings;
    private final Set<String> bookmarks=new LinkedHashSet<>();
    private static final int INK=0xff202124, BLUE=0xff185abc, TINT=0xffeaf1fb;
    private static class Tab {
        WebView page;
        String resumeUrl,caption,lastUrl;
        String title(){
            if(resumeUrl!=null)return "休眠 · "+caption;
            return page==null?"新标签页":page.getTitle()==null?page.getUrl():page.getTitle();
        }
        boolean restorable(){
            if(page==null||page.getProgress()!=100)return false;
            String url=page.getUrl();
            return url!=null&&(url.startsWith("https://")||url.startsWith("http://"));
        }
    }
    private Tab current;
    private EditText address;
    private TextView heading,tabs;
    private FrameLayout canvas;
    private View start;
    private final List<Tab> views=new ArrayList<>();
    private boolean busy;
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private void note(String text){Toast.makeText(this,text,Toast.LENGTH_LONG).show();}
    private LinearLayout row(int orientation){
        LinearLayout l=new LinearLayout(this);l.setOrientation(orientation);
        l.setGravity(Gravity.CENTER_VERTICAL);return l;
    }
    private GradientDrawable fill(int color,int radius){
        GradientDrawable shape=new GradientDrawable();shape.setColor(color);shape.setCornerRadius(dp(radius));return shape;
    }
    private TextView label(String title,int size){
        TextView t=new TextView(this);t.setText(title);t.setSingleLine();t.setTextSize(size);
        t.setEllipsize(android.text.TextUtils.TruncateAt.END);t.setTextColor(INK);t.setGravity(Gravity.CENTER);return t;
    }
    private TextView button(LinearLayout l,String name,String description,View.OnClickListener action){
        TextView t=label(name,24);t.setContentDescription(description);
        t.setBackgroundResource(android.R.drawable.list_selector_background);
        t.setOnClickListener(action);l.addView(t,dp(48),dp(48));return t;
    }
    private void configure(String value){
        try{settings=new JSONObject(value);}catch(JSONException e){throw new IllegalStateException(e);}
        config=value;bookmarks.clear();
        JSONArray items=settings.optJSONArray("bookmarks");
        for(int i=0;i<items.length();i++)bookmarks.add(items.optString(i));
    }
    private void applySettings(WebView w){
        w.getSettings().setJavaScriptEnabled(settings.optBoolean("javascript"));
        w.getSettings().setTextZoom(settings.optInt("zoom",100));
    }
    private void apply(String data)throws Exception{
        String s=core(2,data);
        if(!prefs.edit().putString("config",s).commit()) throw new IOException("配置写入失败");
        configure(s);
        for(Tab t:views)if(t.page!=null)applySettings(t.page);
        refresh();
    }
    private void refresh(){
        if(current==null)return;
        WebView web=current.page;
        String url=web==null?"":web.getUrl();
        if(!address.hasFocus()&&url!=null&&!url.contentEquals(address.getText())){
            address.setText(url);address.setSelection(0);
        }
        String title=current.title();
        heading.setText("My New Browser  "+version+(title==null?"":"   ·   "+title));
        tabs.setText(String.valueOf(views.size()));
    }
    private void focusAddress(){
        address.requestFocus();address.selectAll();
        getSystemService(InputMethodManager.class).showSoftInput(address,InputMethodManager.SHOW_IMPLICIT);
    }
    private View startPage(){
        LinearLayout body=row(LinearLayout.VERTICAL);body.setGravity(Gravity.CENTER);
        body.setPadding(dp(24),0,dp(24),dp(48));
        TextView brand=label("My Browser",32);brand.setTextColor(BLUE);
        brand.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));body.addView(brand,-1,dp(78));
        TextView search=label("搜索或输入网址",16);search.setBackground(fill(TINT,28));
        search.setTextColor(0xff46566a);search.setOnClickListener(v->focusAddress());body.addView(search,-1,dp(54));
        LinearLayout shortcuts=row(LinearLayout.HORIZONTAL);body.addView(shortcuts,-1,dp(90));
        for(String name:new String[]{"打开首页","书签"}){
            TextView item=label(name,15);item.setTextColor(BLUE);item.setBackground(fill(0xfff3f6fc,18));
            item.setOnClickListener(v->{if(name.equals("书签"))showBookmarks();else navigate(settings.optString("home"));});
            LinearLayout.LayoutParams size=new LinearLayout.LayoutParams(0,dp(48),1);
            size.setMargins(dp(5),0,dp(5),0);shortcuts.addView(item,size);
        }
        return body;
    }
    private void select(Tab t){
        if(current!=null&&current.page!=null)current.page.onPause();
        canvas.removeAllViews();current=t;
        String pending=t.resumeUrl;
        t.resumeUrl=null;t.caption=null;
        View child=t.page==null?start:t.page;
        canvas.addView(child);if(t.page!=null)t.page.onResume();
        canvas.requestFocus();address.clearFocus();
        getSystemService(InputMethodManager.class).hideSoftInputFromWindow(address.getWindowToken(),0);
        if(pending!=null)navigate(pending);
        refresh();
    }
    private void sleep(Tab tab){
        if(tab==current||!tab.restorable()||!views.contains(tab))return;
        String url=tab.page.getUrl();
        new AlertDialog.Builder(this).setTitle("休眠此标签页")
            .setMessage("保留网址并释放网页。切回时会重新加载，表单、播放进度和后退记录可能丢失。")
            .setNegativeButton("取消",null).setPositiveButton("休眠",(d,i)->{
                if(tab==current||!views.contains(tab)||!tab.restorable()||!url.equals(tab.page.getUrl())){
                    note("页面已变化，未休眠");return;
                }
                tab.caption=tab.title();tab.resumeUrl=url;
                WebView old=tab.page;tab.page=null;
                old.destroy();
                refresh();
            }).show();
    }
    private void open(){
        if(views.size()>=24){note("请先关闭部分标签");return;}
        Tab t=new Tab();views.add(t);select(t);
    }
    private void navigate(String url){
        if(current.page==null){
            Tab owner=current;
            WebView w=new WebView(this);
            // Let Android reclaim invisible renderers under memory pressure.
            w.setRendererPriorityPolicy(WebView.RENDERER_PRIORITY_IMPORTANT,prefs.getBoolean("lowerPriority",false));
            WebSettings s=w.getSettings();
            s.setAllowFileAccess(false);s.setAllowContentAccess(false);
            s.setDomStorageEnabled(true);s.setBuiltInZoomControls(true);s.setDisplayZoomControls(false);
            s.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
            applySettings(w);
            w.setWebViewClient(new WebViewClient(){
                @Override public boolean onRenderProcessGone(WebView v,RenderProcessGoneDetail detail){
                    if(owner.page!=v)return true;
                    if(owner==current)canvas.removeView(v);
                    owner.page=null;
                    if(owner!=current&&owner.lastUrl!=null){
                        owner.caption=owner.lastUrl;
                        owner.resumeUrl=owner.lastUrl;
                    }
                    v.destroy();
                    if(owner==current){
                        canvas.addView(start);refresh();
                        if(owner.lastUrl!=null){
                            address.setText(owner.lastUrl);
                            note("网页进程已结束，按地址栏前往可重新加载");
                        }else note("网页进程已结束");
                    }
                    return true;
                }
                @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest r){
                    String scheme=r.getUrl().getScheme();
                    return !"https".equals(scheme)&&!"http".equals(scheme);
                }
                @Override public void onPageStarted(WebView v,String u,Bitmap icon){if(current!=null&&v==current.page)refresh();}
                @Override public void onPageFinished(WebView v,String u){
                    if(owner.page!=v)return;
                    if(u!=null&&(u.startsWith("https://")||u.startsWith("http://")))owner.lastUrl=u;
                    if(owner==current)refresh();
                }
            });
            w.setWebChromeClient(new WebChromeClient(){
                @Override public void onReceivedTitle(WebView v,String title){if(current!=null&&v==current.page)refresh();}
            });
            canvas.removeView(start);current.page=w;canvas.addView(w);
        }
        address.clearFocus();current.page.requestFocus();
        getSystemService(InputMethodManager.class).hideSoftInputFromWindow(address.getWindowToken(),0);
        current.page.loadUrl(url);
    }
    private void close(Tab tab){
        int index=views.indexOf(tab);views.remove(tab);
        if(tab==current){
            canvas.removeAllViews();current=null;
            if(views.isEmpty())open();else select(views.get(Math.min(index,views.size()-1)));
        }
        if(tab.page!=null){WebView old=tab.page;tab.page=null;old.destroy();}
        refresh();
    }
    private void selectTab(){
        LinearLayout list=row(LinearLayout.VERTICAL);list.setPadding(dp(12),dp(8),dp(12),dp(8));
        ScrollView scroll=new ScrollView(this);scroll.addView(list);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("标签页 · "+views.size()).setView(scroll)
            .setPositiveButton("新标签",(d,i)->open()).setNegativeButton("完成",null).create();
        for(Tab tab:views){
            LinearLayout line=row(LinearLayout.HORIZONTAL);
            line.setBackground(fill(tab==current?0xffd6e6ff:0xfff1f4f9,16));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,dp(58));lp.bottomMargin=dp(8);list.addView(line,lp);
            TextView title=label(tab.title(),15);title.setGravity(Gravity.CENTER_VERTICAL);
            title.setPadding(dp(14),0,0,0);title.setOnClickListener(v->{dialog.dismiss();select(tab);});
            line.addView(title,new LinearLayout.LayoutParams(0,-1,1));
            if(tab.resumeUrl!=null)title.setContentDescription("唤醒标签页");
            if(tab!=current&&tab.restorable()){
                TextView release=button(line,"Zz","休眠后台标签",v->{dialog.dismiss();sleep(tab);});
                release.setTextSize(16);release.setTextColor(BLUE);
            }
            button(line,"×","关闭标签",v->{dialog.dismiss();close(tab);});
        }
        dialog.show();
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
    private void showBookmarks(){
        if(bookmarks.isEmpty()){note("还没有书签");return;}
        String[] urls=bookmarks.toArray(new String[0]);
        new AlertDialog.Builder(this).setTitle("书签").setItems(urls,(d,i)->navigate(urls[i])).show();
    }
    private void preferences(){
        String[] options={"设为首页",settings.optBoolean("javascript")?"关闭 JavaScript":"开启 JavaScript",
            "放大文字","缩小文字","导入配置","导出配置","WebDAV 同步","从远端拉取","推送至远端"};
        new AlertDialog.Builder(this).setTitle("设置 · "+settings.optInt("zoom")+"%")
            .setItems(options,(d,i)->{
                try{
                    JSONObject c=new JSONObject(config);
                    WebView w=current.page;
                    switch(i){
                    case 0:if(w!=null&&w.getUrl()!=null){apply(c.put("home",w.getUrl()).toString());prefs.edit().putBoolean("startHome",true).apply();note("首页已更新");}
                           else note("请先打开网页");break;
                    case 1:apply(c.put("javascript",!c.getBoolean("javascript")).toString());if(w!=null)w.reload();break;
                    case 2:case 3:apply(c.put("zoom",Math.min(200,Math.max(50,c.getInt("zoom")+(i==2?10:-10)))).toString());break;
                    case 4:case 5:document(i==4);break;
                    default:dav(i-1);
                    }
                }catch(Exception e){note("无法应用配置");}
            }).show();
    }
    private void lowerPriority(boolean enabled){
        prefs.edit().putBoolean("lowerPriority",enabled).apply();
        for(Tab t:views)if(t.page!=null)
            t.page.setRendererPriorityPolicy(WebView.RENDERER_PRIORITY_IMPORTANT,enabled);
    }
    private void menu(View anchor){
        WebView w=current.page;
        String url=w==null?null:w.getUrl();
        PopupMenu popup=new PopupMenu(this,anchor);
        String[] items={"新标签","刷新","前进",bookmarks.contains(url)?"移除书签":"添加书签","书签","打开首页","设置","浏览器内核"};
        for(int i=0;i<items.length;i++)popup.getMenu().add(0,i+1,i,items[i])
            .setEnabled(i==2?w!=null&&w.canGoForward():i==1||i==3?url!=null:true);
        popup.getMenu().add(0,9,8,"降低后台网页优先级").setCheckable(true)
            .setChecked(prefs.getBoolean("lowerPriority",false));
        popup.setOnMenuItemClickListener(item->{
            switch(item.getItemId()){
            case 1:open();break;
            case 2:w.reload();break;
            case 3:w.goForward();break;
            case 4:
                if(!busy)try{apply(core(4,config,url));note(bookmarks.contains(url)?"已添加书签":"已移除书签");}
                catch(Exception e){note("无法收藏");}
                break;
            case 5:showBookmarks();break;
            case 6:navigate(settings.optString("home"));break;
            case 7:if(busy)note("正在处理配置");else preferences();break;
            case 8:showEngine();break;
            case 9:
                if(prefs.getBoolean("lowerPriority",false))lowerPriority(false);
                else new AlertDialog.Builder(this).setTitle("降低后台网页优先级")
                    .setMessage("内存紧张时系统可能回收不可见的网页进程，可能丢失表单或中断媒体。")
                    .setNegativeButton("取消",null).setPositiveButton("开启",(d,i)->lowerPriority(true)).show();
                break;
            }
            return true;
        });
        popup.show();
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        prefs=getSharedPreferences("browser",MODE_PRIVATE);
        configure(core(2,prefs.getString("config",core(1))));version=core(0);
        getWindow().setStatusBarColor(Color.WHITE);
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR);
        LinearLayout base=row(LinearLayout.VERTICAL);base.setBackgroundColor(Color.WHITE);
        if(Build.VERSION.SDK_INT>=35)base.setOnApplyWindowInsetsListener((v,insets)->{
            v.setPadding(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());return insets;
        });
        heading=label("",12);heading.setTextColor(0xff536578);heading.setGravity(Gravity.CENTER_VERTICAL);
        heading.setPadding(dp(14),0,dp(14),0);base.addView(heading,-1,dp(22));
        LinearLayout nav=row(LinearLayout.HORIZONTAL);base.addView(nav,-1,dp(56));
        button(nav,"＋","新标签",v->open());
        address=new EditText(this);address.setSingleLine();address.setSelectAllOnFocus(true);
        address.setHint("搜索或输入网址");address.setTextSize(15);address.setTextColor(INK);
        address.setHintTextColor(0xff546479);address.setPadding(dp(15),0,dp(12),0);
        address.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_URI);
        address.setImeOptions(EditorInfo.IME_ACTION_GO);address.setBackground(fill(TINT,24));
        nav.addView(address,new LinearLayout.LayoutParams(0,dp(44),1));
        tabs=button(nav,"1","标签页",v->selectTab());tabs.setTextSize(14);tabs.setTypeface(Typeface.DEFAULT_BOLD);
        GradientDrawable outline=fill(Color.TRANSPARENT,6);outline.setStroke(dp(2),INK);
        tabs.setBackground(new android.graphics.drawable.InsetDrawable(outline,dp(12)));
        tabs.setOnLongClickListener(v->{close(current);return true;});
        button(nav,"⋮","菜单",this::menu);
        address.setOnEditorActionListener((v,action,event)->{
            if(action!=EditorInfo.IME_ACTION_GO && (event==null||event.getKeyCode()!=KeyEvent.KEYCODE_ENTER))return false;
            if(event==null||event.getAction()==KeyEvent.ACTION_DOWN)
                try{navigate(core(3,address.getText().toString().trim()));}catch(IllegalArgumentException e){note("请输入有效网址");}
            return true;
        });
        canvas=new FrameLayout(this);canvas.setFocusableInTouchMode(true);
        base.addView(canvas,new LinearLayout.LayoutParams(-1,0,1));
        address.setOnFocusChangeListener((v,focused)->{if(!focused)refresh();});
        start=startPage();setContentView(base);open();
        if(!"https://example.org/".equals(settings.optString("home"))||prefs.getBoolean("startHome",false))navigate(settings.optString("home"));
    }
    @Override public void onBackPressed(){
        if(address.hasFocus()){canvas.requestFocus();refresh();}
        else if(current.page!=null&&current.page.canGoBack())current.page.goBack();
        else if(views.size()>1)close(current);else super.onBackPressed();
    }
    @Override protected void onPause(){if(current!=null&&current.page!=null)current.page.onPause();super.onPause();}
    @Override protected void onResume(){super.onResume();if(current!=null&&current.page!=null)current.page.onResume();}
    @Override protected void onDestroy(){
        io.shutdown();canvas.removeAllViews();current=null;
        for(Tab t:views)if(t.page!=null)t.page.destroy();views.clear();super.onDestroy();
    }
}
