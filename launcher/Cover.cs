// Drawn from geometry. The launcher needs no disc pictures, fonts or icons.
using System;
using System.Globalization;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Workshop {
internal sealed class Cover : FrameworkElement {
    readonly Edition book;
    readonly string dusk, far, mid, near, lit, light = "#FFE4A0";
    DrawingContext d;
    public Cover(Edition e) {
        book = e;
        string[] color = "#BB6287 #914D79 #42295D #22183E #FFAD53".Split(' ');
        dusk = color[0]; far = color[1]; mid = color[2]; near = color[3]; lit = color[4];
    }
    static Color C(string s) { return (Color)ColorConverter.ConvertFromString(s); }
    static Brush B(string s) { return s == null ? null : new SolidColorBrush(C(s)); }
    void Box(double x, double y, double w, double h, string fill) {
        d.DrawRectangle(B(fill), null, new Rect(x,y,w,h));
    }
    void Dot(double x, double y, double r, string fill) {
        d.DrawEllipse(B(fill), null, new Point(x,y), r,r);
    }
    void Shape(string path, string fill, string stroke = null, double width = 1) {
        d.DrawGeometry(B(fill), stroke == null ? null : new Pen(B(stroke),width), Geometry.Parse(path));
    }
    void Line(double x,double y,double a,double b,string color,double w = 1) {
        d.DrawLine(new Pen(B(color),w), new Point(x,y),new Point(a,b));
    }
    void Move(double x,double y,double scale,double degrees) {
        var t = new TransformGroup();
        t.Children.Add(new ScaleTransform(scale,scale));
        t.Children.Add(new RotateTransform(degrees));
        t.Children.Add(new TranslateTransform(x,y));
        d.PushTransform(t);
    }
    void Star(double x, double y, double s) {
        Move(x,y,s,0);
        Shape("M0,-7 L1.5,-1.7 6,0 1.5,1.7 0,7 -1.5,1.7 -6,0 -1.5,-1.7Z",light);
        d.Pop();
    }
    void Spire(double x,double y,double scale, string body, string roof) {
        Move(x,y,scale,0);
        Box(-15,0,30,113,body); Box(-20,13,40,6,body);
        Shape("M-21,4 L-12,-7 -7,-25 -4,-28 0,-55 4,-28 7,-25 12,-7 21,4Z",body);
        Shape("M-21,5 L-12,-6 12,-6 21,5Z",roof);
        Box(-20,7,40,3,body); Box(-10,-16,20,3,roof);
        for(int j=-1;j<2;j++)Box(j*8-1,27,2.5,10,light);
        Dot(0,-47,2.2,light); d.Pop();
    }
    void Landscape() {
        // The city is cut into concentric terraces around a beacon.
        Dot(155,325,89,"#0FFFF5AA"); Dot(155,325,80,"#21FFE9C6");
        Dot(155,325,71,"#FFCC83");
        d.PushClip(new EllipseGeometry(new Point(155,325),71,71));
        Shape("M59,324 Q158,282 251,293 L247,396 39,410Z","#F68D78");
        Shape("M66,343 Q143,310 242,317 L244,328 Q167,317 65,353Z","#FCB16B");
        d.Pop();
        Star(50,277,1.03); Star(232,246,1.05); Star(268,289,0.64);
        Shape("M9,285 L42,247 70,264 106,235",null,"#70F7DECB",1);
        Dot(9,285,2.2,light); Dot(42,247,3,light); Dot(70,264,2.3,light); Dot(106,235,2.7,light);
        Shape("M0,321 L30,303 42,315 68,300 115,356 147,337 188,356 242,290 271,311 315,273 V456 H0Z",far);
        Shape("M-6,352 L44,332 68,368 105,354 218,365 243,337 285,353 315,311 V441 H-6Z","#623A73");
        Spire(34,347,0.74,mid,far); Spire(69,369,0.52,mid,far);
        Spire(250,347,0.61,mid,far); Spire(268,327,0.98,mid,far);
        Shape("M-6,417 L34,361 72,393 115,361 250,377 287,362 314,366 V486 H-6Z",mid);
        Move(154,380,1,0);
        for(int i=-1;i<=1;i+=2) {
            Spire(i*57,-17,0.70,near,"#CF7961");
            Spire(i*97,7,0.95,near,"#CF7961");
        }
        Spire(0,-44,1.45,near,"#EF9860");
        for(int j=0;j<6;j++) {
            int y=-25+j*14,w=36+j*14;
            Box(-w,y,2*w,16,near); Box(-w-4,y-3,w*2+8,3,"#E79058");
            Box(-w,y+2,w*2,2,mid);
            for(int k=0;k<j+1;k++) {
                Box(-w+6+k*12,y+7,4,5,lit);
                Box(w-10-k*12,y+7,4,5,lit);
            }
        }
        Shape("M-36,63 L-16,-22 L16,-22 36,63Z","#623462");
        for(int k=0;k<10;k++)Line(-17-2*k,-17+8*k,17+2*k,-17+8*k,"#F7AC68",1.5);
        Box(-23,-46,46,31,near);
        Shape("M-10,-18 V-37 L0,-45 10,-37 V-18 Z","#FFB35A");
        Shape("M-6,-18 V-35 L0,-40 6,-35 V-18 Z","#FFF5B9");
        Dot(0,-61,8.2,"#84477D"); Dot(0,-61,5.9,"#7CF5DE"); Star(0,-61,0.81);
        d.Pop();
        Box(0,437,309,78,"#342959");
        for(int k=0;k<37;k++) {
            double y=439+k*1.8,x=155+Math.Cos(1.76*k)*k*0.74,w=7+(k*19)%24;
            Line(x-w,y,x+w,y,k%3==0?lit:"#B46A87",1.35);
        }
        Shape("M-5,377 L35,402 52,452 117,474 130,503 162,513 225,473 274,453 290,411 311,385 319,540 H-5Z",near);
        Shape("M-5,388 Q48,425 54,398 L80,419 49,426Z",near);
        Star(71,467,0.6); Star(246,440,0.64);
    }
    protected override void OnRender(DrawingContext g) {
        d = g;
        var sky = new LinearGradientBrush();
        sky.StartPoint = new Point(0,0); sky.EndPoint = new Point(0,1);
        sky.GradientStops.Add(new GradientStop(C(book.baseColor),0.13));
        sky.GradientStops.Add(new GradientStop(C(dusk),0.73));
        sky.GradientStops.Add(new GradientStop(C(near),1));
        d.DrawRectangle(sky,null,new Rect(0,0,309,568));
        var r = new Random(204);
        for (int i=0;i<115;i++) Dot(r.Next(10,300),r.Next(221,373),0.25+r.NextDouble(), "#BFFFE9C2");
        Landscape();
        Box(0,515,309,53,near);
        Line(26,515,283,515,"#38FFE7B6");
        d = null;
    }
}
}
