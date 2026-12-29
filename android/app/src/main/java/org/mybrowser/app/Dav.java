package org.mybrowser.app;

import android.util.Base64;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import javax.net.ssl.HttpsURLConnection;

final class Dav {
    private final URL url;
    private final String auth;
    private String etag;
    Dav(String file,String user,String password)throws Exception {
        url=new URL(MainActivity.core(8,file));
        if(url.getUserInfo()!=null) throw new IOException("URL credentials are not allowed");
        auth=user.isEmpty()?null:"Basic "+Base64.encodeToString(
            (user+":"+password).getBytes(StandardCharsets.UTF_8),Base64.NO_WRAP);
    }
    static String read(InputStream src)throws IOException {
        if(src==null)throw new IOException("Cannot open document");
        try(InputStream in=src; ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buffer=new byte[8192];
            for(int n;(n=in.read(buffer))!=-1;){
                if(out.size()+n>524288)throw new IOException("Config exceeds 512 KiB");
                out.write(buffer,0,n);
            }
            return out.toString("UTF-8");
        }
    }
    private HttpsURLConnection open() throws IOException {
        HttpsURLConnection c=(HttpsURLConnection)url.openConnection();
        c.setInstanceFollowRedirects(false);
        c.setConnectTimeout(10000);c.setReadTimeout(20000);c.setUseCaches(false);
        c.setRequestProperty("Accept-Encoding","identity");
        if(auth!=null)c.setRequestProperty("Authorization",auth);
        return c;
    }
    private String get()throws IOException {
        HttpsURLConnection c=open();
        try {
            int code=c.getResponseCode();
            if(code==404)return "";
            if(code!=200)throw new IOException("WebDAV GET HTTP "+code);
            etag=c.getHeaderField("ETag");
            String s=read(c.getInputStream());
            if(s.isEmpty())throw new IOException("Empty remote settings");
            return s;
        } finally {c.disconnect();}
    }
    String sync(int mode,String local,String base)throws Exception {
        String remote=get();
        String result=MainActivity.core(mode,local,remote,base);
        if(!result.startsWith("push\n"))return result;
        if(etag!=null && etag.startsWith("W/")){
            Thread.sleep(1200);
            if(!remote.equals(get()))throw new IOException("Remote changed");
        }
        HttpsURLConnection c=open();
        try {
            c.setRequestMethod("PUT");c.setDoOutput(true);
            if(remote.isEmpty())c.setRequestProperty("If-None-Match","*");
            else if(etag!=null && etag.startsWith("\"") && etag.endsWith("\""))
                c.setRequestProperty("If-Match",etag);
            else throw new IOException("Strong WebDAV ETag required");
            c.setRequestProperty("Content-Type","application/json");
            byte[] body=local.getBytes(StandardCharsets.UTF_8);
            c.setFixedLengthStreamingMode(body.length);
            try(OutputStream out=c.getOutputStream()){out.write(body);}
            int code=c.getResponseCode();
            if(code!=200&&code!=201&&code!=204)throw new IOException("WebDAV PUT HTTP "+code);
            return result;
        } finally {c.disconnect();}
    }
}
