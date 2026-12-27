package local.couch.companion;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.ImageFormat;
import android.hardware.Camera;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import com.google.zxing.*;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.qrcode.QRCodeReader;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Private camera screen. Only a parsed LAN invitation can leave this activity. */
@SuppressWarnings("deprecation")
public final class Scanner extends Activity implements SurfaceHolder.Callback {
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private Camera camera;
    private SurfaceHolder surface;
    private boolean active;
    private TextView hint;
    private SurfaceView preview;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        FrameLayout root=new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);
        preview=new SurfaceView(this);
        root.addView(preview);
        preview.getHolder().addCallback(this);
        hint=new TextView(this);
        hint.setGravity(Gravity.CENTER);
        hint.setTextColor(Color.WHITE);
        hint.setTextSize(18);
        hint.setBackgroundColor(0xCC29263E);
        hint.setPadding(16,18,16,18);
        hint.setText("Point at the player QR code on your TV");
        root.addView(hint,new FrameLayout.LayoutParams(-1,-2,Gravity.TOP));
        Button back=new Button(this);
        back.setText("Back to connection options");
        back.setOnClickListener(v -> finish());
        root.addView(back,new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL));
        setContentView(root);
    }

    @Override protected void onResume(){super.onResume();active=true;start();}
    @Override protected void onPause(){active=false;close();super.onPause();}
    @Override protected void onDestroy(){worker.shutdownNow();super.onDestroy();}
    public void surfaceCreated(SurfaceHolder holder){surface=holder;start();}
    public void surfaceChanged(SurfaceHolder holder,int format,int w,int h){}
    public void surfaceDestroyed(SurfaceHolder holder){surface=null;close();}
    private void close(){
        Camera old=camera;
        camera=null;
        if(old!=null)old.release();
    }
    private void unavailable(){
        close();
        Toast.makeText(this,"Camera unavailable. Try entering the PC address.",Toast.LENGTH_LONG).show();
        finish();
    }
    private void start(){
        if(!active || surface==null || camera!=null || isFinishing())return;
        try {
            Camera.CameraInfo info=new Camera.CameraInfo();
            int id=0;
            for(;id<Camera.getNumberOfCameras();id++){
                Camera.getCameraInfo(id,info);
                if(info.facing==Camera.CameraInfo.CAMERA_FACING_BACK)break;
            }
            if(id==Camera.getNumberOfCameras()){unavailable();return;}
            camera=Camera.open(id);
            int rotation=(info.orientation+360-getWindowManager().getDefaultDisplay().getRotation()*90)%360;
            camera.setDisplayOrientation(rotation);
            Camera.Parameters params=camera.getParameters();
            Camera.Size best=params.getPreviewSize();
            for(Camera.Size s:params.getSupportedPreviewSizes()){
                if(Math.abs(s.width-1280)+Math.abs(s.height-720) <
                   Math.abs(best.width-1280)+Math.abs(best.height-720))best=s;
            }
            params.setPreviewSize(best.width,best.height);
            params.setPreviewFormat(ImageFormat.NV21);
            if(params.getSupportedFocusModes().contains(Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE))
                params.setFocusMode(Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE);
            camera.setParameters(params);
            float ratio=rotation%180==0?(float)best.width/best.height:(float)best.height/best.width;
            View parent=(View)preview.getParent();
            int w=Math.min(parent.getWidth(),Math.round(parent.getHeight()*ratio));
            if(w>0)preview.setLayoutParams(new FrameLayout.LayoutParams(w,Math.round(w/ratio),Gravity.CENTER));
            camera.setPreviewDisplay(surface);
            camera.startPreview();
            sample();
        } catch(Exception e){unavailable();}
    }
    private void sample(){
        if(camera==null || !active || isFinishing())return;
        try {
            camera.setOneShotPreviewCallback((data,source)->{
                if(camera!=source || !active || isFinishing())return;
                if(data==null){unavailable();return;}
                Camera.Size size=source.getParameters().getPreviewSize();
                worker.execute(()->{
                    String raw=null;
                    try {
                        LuminanceSource image=new PlanarYUVLuminanceSource(data,size.width,size.height,
                            0,0,size.width,size.height,false);
                        raw=new QRCodeReader().decode(new BinaryBitmap(new HybridBinarizer(image))).getText();
                    } catch(ReaderException | RuntimeException ignored){}
                    String invite=HomeAddress.invite(raw);
                    boolean wrong=raw!=null;
                    runOnUiThread(()->{
                        if(camera!=source || !active || isFinishing())return;
                        if(invite!=null){
                            setResult(RESULT_OK,new Intent().putExtra("invite",invite));
                            finish();
                        } else {
                            if(wrong)hint.setText("Use the player code. If you see Android on TV, press Y.");
                            preview.postDelayed(this::sample,125);
                        }
                    });
                });
            });
        } catch(RuntimeException e){unavailable();}
    }
}
