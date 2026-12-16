package org.pocsag.mobile;

import android.content.Context;
import android.graphics.*;
import android.view.View;

/** Draw the original once, keeping the complete pager in the safe area.
 * The extra vertical area uses just the stars from the top of the same photo. */
final class PagerBackground extends View {
    private static Bitmap photo,sky;
    private final Paint image=new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint extension=new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint fade=new Paint();
    private final RectF frame=new RectF();
    PagerBackground(Context c){
        super(c);
        if(photo==null){
            photo=BitmapFactory.decodeResource(getResources(),R.drawable.alerte_fond);
            int w=photo.getWidth(),h=photo.getHeight();
            sky=Bitmap.createBitmap(photo,w*63/100,0,w*36/100,h/10);
        }
    }
    @Override protected void onSizeChanged(int w,int h,int oldW,int oldH){
        if(w==0||h==0)return;
        float scale=Math.min(w*1.10f/photo.getWidth(),h*1.25f/photo.getHeight());
        float width=photo.getWidth()*scale,height=photo.getHeight()*scale;
        float left=Math.max(w-width,Math.min(0,w*.5f-width*.55f));
        if(width<w)left=(w-width)/2;
        float top=h-height;
        frame.set(left,top,left+width,h);
        BitmapShader stars=new BitmapShader(sky,Shader.TileMode.MIRROR,Shader.TileMode.MIRROR);
        Matrix matrix=new Matrix();float zoom=w/(float)sky.getWidth();
        matrix.setScale(zoom,zoom);stars.setLocalMatrix(matrix);extension.setShader(stars);
        float seam=Math.max(0,top);
        fade.setShader(new LinearGradient(0,seam-height*.16f,0,seam+height*.14f,
                new int[]{0x0004183a,0xff04183a,0x0004183a},null,Shader.TileMode.CLAMP));
        if(frame.left>0){
            float band=frame.width()*.09f;
            fade.setShader(new LinearGradient(frame.left-band,0,frame.left+band,0,
                    new int[]{0x0004183a,0xff04183a,0x0004183a},null,Shader.TileMode.CLAMP));
        }
        invalidate();
    }
    @Override protected void onDraw(Canvas canvas){
        canvas.drawRect(0,0,getWidth(),getHeight(),extension);
        canvas.drawBitmap(photo,null,frame,image);
        if(frame.top>0)canvas.drawRect(0,0,getWidth(),getHeight(),fade);
        if(frame.left>0){
            canvas.drawRect(0,0,getWidth(),getHeight(),fade);
            canvas.save();canvas.scale(-1,1,getWidth()/2f,0);
            canvas.drawRect(0,0,getWidth(),getHeight(),fade);canvas.restore();
        }
    }
}
