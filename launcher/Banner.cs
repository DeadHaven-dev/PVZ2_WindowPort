using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Windows.Forms;

sealed class Banner : Control {
    Bitmap title;
    static Color C(string hex) {return ColorTranslator.FromHtml("#"+hex);}
    public Banner() {
        DoubleBuffered=true;
        RefreshArt();
    }
    internal void RefreshArt(){
        string root=AppDomain.CurrentDomain.BaseDirectory;
        foreach(string path in new[]{ Path.Combine(root,@".local\title.png"),Path.Combine(root,@"build\assets\titleImage.png") }){
            if(!File.Exists(path))continue;
            try{
                // Release the file before CMake runs again.
                using(var source=Image.FromFile(path)){
                    var fresh=new Bitmap(source);
                    if(title!=null)title.Dispose();
                    title=fresh;
                }
                Invalidate();return;
            }catch(IOException){}catch(ArgumentException){}catch(OutOfMemoryException){}
        }
    }
    protected override void Dispose(bool disposing){
        if(disposing && title!=null)title.Dispose();
        base.Dispose(disposing);
    }
    static void Word(Graphics g,string word,float x,float y,float size,Color top,Color bottom){
        using(var path=new GraphicsPath())
        using(var face=new Font("Segoe UI Black",size,FontStyle.Bold,GraphicsUnit.Pixel)){
            path.AddString(word,face.FontFamily,(int)face.Style,size,new PointF(x,y),StringFormat.GenericTypographic);
            using(var outline=new Pen(C("142432"),9f){LineJoin=LineJoin.Round})
            using(var ink=new LinearGradientBrush(path.GetBounds(),top,bottom,90f)){
                g.DrawPath(outline,path);g.FillPath(ink,path);
            }
        }
    }
    // Before import there is no game artwork. Use local type and colors only.
    void FirstRun(Graphics g){
        g.ScaleTransform(Width/940f,Height/288f);
        using(var sky=new LinearGradientBrush(new Rectangle(0,0,940,288),C("FC6B2A"),C("0F889C"),90f)){
            sky.InterpolationColors=new ColorBlend{Colors=new[]{C("DD4720"),C("FFA53F"),C("7CDBCA"),C("108790")},Positions=new[]{0f,.38f,.69f,1f}};
            g.FillRectangle(sky,0,0,940,288);
        }
        using(var light=new SolidBrush(Color.FromArgb(36,Color.White))){
            for(double a=0;a<6.28;a+=Math.PI/12)
                g.FillPolygon(light,new[]{new PointF(470,150),
                    new PointF(470+620*(float)Math.Cos(a),150+620*(float)Math.Sin(a)),
                    new PointF(470+620*(float)Math.Cos(a+.115),150+620*(float)Math.Sin(a+.115))});
        }
        float scale=Math.Min(1,Height/288f);
        g.ResetTransform();g.TranslateTransform((Width-940*scale)*.5f,0);g.ScaleTransform(scale,scale);
        Word(g,"PLANTS",217,11,91,C("D9FF3C"),C("32B139"));
        Word(g,"ZOMBIES",203,135,84,C("F6FBFB"),C("9BAEB9"));
        Word(g,"2",603,-10,215,C("FFCB26"),C("F45C10"));
        Word(g,"VS.",361,100,40,C("FFFEC8"),C("FFD046"));
        using(var small=new Font("Segoe UI",10,FontStyle.Bold)){
            var format=new StringFormat{Alignment=StringAlignment.Center};
            g.DrawString("WINDOWS   /   1.6.2   /   NORTH AMERICA",small,Brushes.White,new PointF(470,248),format);
            format.Dispose();
        }
    }
    protected override void OnPaint(PaintEventArgs e){
        var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        if(title==null){FirstRun(g);return;}
        g.Clear(C("102A36"));
        // Crop only the empty vertical margins around the title. Preserve
        // the original aspect ratio and both sides of the character lineup.
        g.InterpolationMode=InterpolationMode.HighQualityBicubic;
        float scale=Math.Min((float)Width/title.Width,Height/(title.Height*.447f));
        float w=title.Width*scale,h=title.Height*scale;
        float y=Height*.5f-h*.465f;
        g.DrawImage(title,(Width-w)/2,y,w,h);
    }
}
