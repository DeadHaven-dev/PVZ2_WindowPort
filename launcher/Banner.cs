using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Windows.Forms;

sealed class GardenButton : Button {
    readonly bool leaf;
    bool over,down;
    public GardenButton(bool primary){leaf=primary;DoubleBuffered=true;}
    protected override void OnMouseEnter(EventArgs e){over=true;base.OnMouseEnter(e);Invalidate();}
    protected override void OnMouseLeave(EventArgs e){over=down=false;base.OnMouseLeave(e);Invalidate();}
    protected override void OnMouseDown(MouseEventArgs e){down=true;base.OnMouseDown(e);Invalidate();}
    protected override void OnMouseUp(MouseEventArgs e){down=false;base.OnMouseUp(e);Invalidate();}
    static GraphicsPath Shape(int x,int y,int w,int h){
        var path=new GraphicsPath();
        path.AddArc(x,y,14,14,180,90);path.AddArc(x+w-14,y,14,14,270,90);
        path.AddArc(x+w-14,y+h-14,14,14,0,90);path.AddArc(x,y+h-14,14,14,90,90);
        path.CloseFigure();return path;
    }
    protected override void OnPaint(PaintEventArgs e){
        var g=e.Graphics;g.Clear(Parent.BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;
        Color a=ColorTranslator.FromHtml(!Enabled?"#627474":leaf?over?"#F3FF9C":"#D6FA6C":over?"#B28FEF":"#9367DB");
        Color b=ColorTranslator.FromHtml(!Enabled?"#364947":leaf?"#6EC824":"#5D36A4");
        int y=down?4:1;
        using(var back=Shape(1,1,Width-2,Height-2))
        using(var face=Shape(2,y,Width-4,Height-6))
        using(var border=new Pen(Color.FromArgb(13,30,28),2))
        using(var rim=new Pen(Color.FromArgb(115,Color.White),1))
        using(var depth=new SolidBrush(leaf?Color.FromArgb(43,95,18):Color.FromArgb(49,28,78)))
        using(var fill=new LinearGradientBrush(face.GetBounds(),a,b,90)){
            g.FillPath(depth,back);g.DrawPath(border,back);g.FillPath(fill,face);g.DrawPath(rim,face);
        }
        var area=new Rectangle(2,y,Width-4,Height-6);
        var flags=TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine;
        TextRenderer.DrawText(g,Text,Font,area,Enabled?ForeColor:Color.Silver,flags);
        if(Focused&&ShowFocusCues)ControlPaint.DrawFocusRectangle(g,Rectangle.Inflate(area,-5,-4));
    }
}

sealed class Banner : Control {
    Bitmap title;
    bool modern;
    static Color C(string hex) {return ColorTranslator.FromHtml("#"+hex);}
    public Banner() {
        DoubleBuffered=true;
        RefreshArt();
    }
    internal void RefreshArt(string dir=null,bool latest=true){
        string root=dir??AppDomain.CurrentDomain.BaseDirectory;
        string game=Path.Combine(root,@"build-13.6.3\Release\content\title.png");
        string plate=Path.Combine(root,@"build\assets\its-about-time.png");
        string old=Path.Combine(root,@"build\assets\titleImage.png");
        string cache=Path.Combine(root,@".local\title.png");
        foreach(string path in latest?new[]{plate,old,game,cache}:new[]{plate,old,cache,game}){
            if(!File.Exists(path))continue;
            try{
                // Release the file before CMake runs again.
                using(var source=Image.FromFile(path)){
                    var fresh=new Bitmap(source);
                    if(title!=null)title.Dispose();
                    title=fresh;modern=source.Width*3==source.Height*4;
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
            g.DrawString("WINDOWS   /   NORTH AMERICA",small,Brushes.White,new PointF(470,248),format);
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
        if(modern)scale=(float)Width/title.Width;
        float w=title.Width*scale,h=title.Height*scale;
        float y=Height*.5f-h*.465f;
        g.DrawImage(title,(Width-w)/2,y,w,h);
    }
}
