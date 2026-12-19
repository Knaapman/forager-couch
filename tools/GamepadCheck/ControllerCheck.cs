using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows.Forms;

// Only GetState is resolved. No DLL peers, input injection, vibration or hooks.
static class Input {
    [StructLayout(LayoutKind.Sequential)]
    public struct Report {
        public uint Packet;
        public ushort Buttons;
        public byte LT, RT;
        public short LX, LY, RX, RY;
    }
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, ExactSpelling=true)]
    static extern IntPtr LoadLibraryExW(string path, IntPtr reserved, uint flags);
    [DllImport("kernel32.dll", CharSet=CharSet.Ansi, ExactSpelling=true)]
    static extern IntPtr GetProcAddress(IntPtr library, string name);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate uint Reader(uint index, out Report report);
    public static Reader Open() {
        const uint SearchSystem32 = 0x800;
        IntPtr dll = LoadLibraryExW(Path.Combine(Environment.SystemDirectory,"xinput1_3.dll"),
                                    IntPtr.Zero, SearchSystem32);
        if (dll == IntPtr.Zero) return null;
        IntPtr fn = GetProcAddress(dll,"XInputGetState");
        return fn == IntPtr.Zero ? null :
            (Reader)Marshal.GetDelegateForFunctionPointer(fn,typeof(Reader));
    }
}

class Pad {
    public Input.Report State;
    public bool Online, Seen, Show;
    public long Change, Probe, Hold = -1;
    // Match XInput's radial dead zones and trigger threshold used by
    // the in-game control panels. Squaring two -32768 axes exceeds int.
    static bool Outside(short x, short y, int radius) {
        return (long)x*x+(long)y*y > (long)radius*radius;
    }
    public bool Left { get { return Outside(State.LX,State.LY,7849); } }
    public bool Right { get { return Outside(State.RX,State.RY,8689); } }
    public bool Active { get { return Left || Right || State.LT>30 || State.RT>30 ||
        (State.Buttons & 0xf3ff)!=0; } }
    public void Update(bool connected, Input.Report report, long now, bool focused) {
        if (!Online || State.Packet != report.Packet) Change = now;
        Show=connected && focused && (report.Buttons & 0xf3ff)==16 && (State.Buttons & 16)==0;
        Online = connected;
        Seen |= connected;
        State = connected ? report : new Input.Report();
        if (!focused || !connected || (State.Buttons & 0x30) != 0x30) Hold = -1;
        else if (Hold < 0) Hold = now;
        Probe = now + (connected ? 15 : 600);
    }
    public string Status(long now) {
        if (!Online) return Seen ? "Disconnected" : "Empty";
        return now-Change >= 12000 ? "Idle" : "Connected";
    }
}

class Dashboard {
    public readonly Pad[] Pads = {new Pad(),new Pad(),new Pad(),new Pad()};
    public readonly int[] Card = {-1,-1};
    public bool Missing, Preview;
    int count, nextSide;
    long held;
    Graphics g;
    const int White=0xf2f6ff, Muted=0xb3c3d6, Ground=0x0d1523, Panel=0x192639, Off=0x293950;
    const int Mint=0x66eac6, Gold=0xffc777;
    static Color Ink(int rgb) { return Color.FromArgb(unchecked((int)0xff000000)|rgb); }

    // Keep an active device on its original side when the other disconnects.
    public bool Arrange(long now) {
        count=0; held=0;
        for (int i=0;i<4;i++) {
            Pad p=Pads[i];
            if (!p.Online) continue;
            count++;
            if (p.Hold>=0) held=Math.Max(held,now-p.Hold);
            if (Card[0]==i || Card[1]==i) continue;
            for (int side=0;side<2;side++) {
                if (Card[side]>=0 && Pads[Card[side]].Online) continue;
                Card[side]=i;
                break;
            }
        }
        // A Steam Input duplicate or virtual pad can occupy one of the
        // first two slots. Let the player inspect either extra, preserving
        // the most recently requested panel if two pads are selected.
        for(int i=0;i<4;i++) {
            if(!Pads[i].Show) continue;
            Pads[i].Show=false;
            if(count<=2) continue;
            if(Card[0]==i || Card[1]==i) {
                nextSide=Card[0]==i?1:0;
                continue;
            }
            Card[nextSide]=i;
            nextSide=1-nextSide;
        }
        return held>=1500;
    }
    void Box(int x,int y,int w,int h,int color) {
        using (var b=new SolidBrush(Ink(color))) g.FillRectangle(b,x,y,w,h);
    }
    void Text(string s,int x,int y,int size,int color,bool center=false,bool bold=false) {
        using (var face=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel))
        using (var b=new SolidBrush(Ink(color)))
        using (var fmt=new StringFormat()) {
            fmt.Alignment=center?StringAlignment.Center:StringAlignment.Near;
            fmt.LineAlignment=StringAlignment.Center;
            g.DrawString(s,face,b,x,y,fmt);
        }
    }
    void Stick(string name,int x,short h,short v,int tint,bool active) {
        const int y=322;
        using (var b=new SolidBrush(Ink(Ground))) g.FillEllipse(b,x-75,y-75,150,150);
        using (var pen=new Pen(Ink(0x415572),2)) {
            g.DrawEllipse(pen,x-75,y-75,150,150);
            g.DrawLine(pen,x,y-75,x,y+75);
            g.DrawLine(pen,x-75,y,x+75,y);
        }
        double divisor=Math.Max(32768,Math.Sqrt((double)h*h+(double)v*v));
        float sx=x+(float)(h*60/divisor), sy=y-(float)(v*60/divisor);
        using (var b=new SolidBrush(Ink(tint))) g.FillEllipse(b,sx-14,sy-14,28,28);
        Text(name+(active?" ACTIVE":" STICK"),x,426,21,active?tint:Muted,true,true);
    }
    void Trigger(string name,int x,int y,byte value,int tint) {
        Text(name,x,y,23,White,false,true);
        Text((int)Math.Round(value*100.0/255)+"%",x+105,y,22,value>30?tint:Muted,true,true);
        Box(x,y+21,144,11,Off);
        Box(x,y+21,(int)Math.Round(value*144.0/255),11,tint);
    }
    static readonly string[] Names={"A","B","X","Y","LB","RB","LS","RS","UP","DOWN","LEFT","RIGHT","BACK","START"};
    static readonly int[] Masks={4096,8192,16384,32768,256,512,64,128,1,2,4,8,32,16};
    void DrawCard(int side,long now) {
        int x=48+side*684, i=Card[side], tint=side==0?Mint:Gold;
        Pad p=i<0 ? null : Pads[i];
        bool online=p!=null && p.Online;
        Box(x,140,660,490,Panel);
        Box(x,140,660,5,online?tint:Off);
        Text(i<0?"Waiting for a controller":"XInput slot "+i,x+28,186,32,online?tint:Muted,false,true);
        if (p!=null) Text(p.Status(now),x+535,186,23,Muted,true);
        Box(x+28,223,604,2,Off);
        if (!online) {
            Text("Connect or wake a pad",x+330,370,34,White,true,true);
            Text("Then move a stick to check the signal.",x+330,426,24,Muted,true);
            return;
        }
        var r=p.State;
        Stick("LEFT",x+137,r.LX,r.LY,tint,p.Left);
        Stick("RIGHT",x+523,r.RX,r.RY,tint,p.Right);
        Trigger("LT",x+258,279,r.LT,tint);
        Trigger("RT",x+258,355,r.RT,tint);
        for(int k=0;k<Names.Length;k++) {
            bool on=(r.Buttons & Masks[k])!=0;
            int row=k<8?0:1, w=row==0?77:103;
            int left=x+24+(row==0?k:k-8)*w, top=462+row*72;
            Box(left,top,w-8,59,on?tint:Off);
            Text(Names[k],left+(w-8)/2,top+29,22,on?Ground:White,true,true);
        }
    }
    public void Draw(Graphics canvas,int w,int h,long now) {
        g=canvas;
        g.Clear(Ink(Ground));
        float scale=Math.Min(w/1440f,h/810f);
        if (scale<=0) return;
        g.TranslateTransform((w-1440*scale)/2,(h-810*scale)/2);
        g.ScaleTransform(scale,scale);
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
        Text("Controller check",46,53,43,White,false,true);
        string info=count>2?"Tap Start on each pad you want to see. Look for duplicate responses below.":
                    "Move one pad at a time. Both sticks should stop showing ACTIVE when released.";
        Text(info,48,105,24,Muted);
        Text(Preview?"SIMULATED":count+" / 4 CONNECTED",1248,56,25,count>2?Gold:Mint,true,true);
        DrawCard(0,now); DrawCard(1,now);
        for (int i=0;i<4;i++) {
            bool extra=Pads[i].Online && Card[0]!=i && Card[1]!=i;
            int x=48+i*340;
            Text("Slot "+i,x,680,23,Muted,false,true);
            bool active=Pads[i].Active;
            Text((extra?"Extra / ":"")+(active?"Active":Pads[i].Status(now)),x+92,680,23,extra?Gold:active?Mint:White);
        }
        Box(48,718,1344,2,Off);
        if (held>0) Box(48,714,(int)Math.Min(1344,1344*held/1500),6,Mint);
        Text(Missing?"System XInput 1.3 unavailable. Close with Esc or the window button.":
            "Hold  BACK + START  for 1.5 seconds to close     /     Esc also exits",720,764,24,White,true,true);
    }
}

class ControllerCheck : Form {
    readonly Dashboard dashboard=new Dashboard();
    readonly Input.Reader read=Input.Open();
    readonly Timer timer=new Timer();
    readonly System.Diagnostics.Stopwatch clock=System.Diagnostics.Stopwatch.StartNew();
    ControllerCheck() {
        Text="Controller check";
        DoubleBuffered=true;
        BackColor=Color.FromArgb(13,21,35);
        WindowState=FormWindowState.Maximized;
        MinimumSize=new Size(780,480);
        dashboard.Missing=read==null;
        KeyDown+=delegate(object sender,KeyEventArgs e){if(e.KeyCode==Keys.Escape) Close();};
        timer.Interval=25;
        timer.Tick+=delegate {
            long now=clock.ElapsedMilliseconds;
            if(read!=null) for(uint i=0;i<4;i++) {
                Pad pad=dashboard.Pads[i];
                if(now<pad.Probe) continue;
                Input.Report state;
                bool connected=read(i,out state)==0;
                pad.Update(connected,state,now,ContainsFocus);
            }
            if (dashboard.Arrange(now)) Close();
            else Invalidate();
        };
        FormClosed+=delegate {timer.Dispose();};
        timer.Start();
    }
    protected override void OnPaint(PaintEventArgs e) {
        dashboard.Draw(e.Graphics,ClientSize.Width,ClientSize.Height,clock.ElapsedMilliseconds);
    }
    static int Test() {
        if(Marshal.SizeOf(typeof(Input.Report))!=16 || IntPtr.Size!=4) return 1;
        var d=new Dashboard { Preview=true };
        var a=new Input.Report { Packet=1, Buttons=0x1101, LX=19000, LY=25000, LT=220, RT=45 };
        var b=new Input.Report { Packet=3, Buttons=0x4208, RX=-22000, RY=-19000, LT=32, RT=248 };
        d.Pads[0].Update(true,a,0,true);
        d.Pads[2].Update(true,b,0,true);
        d.Arrange(0);
        if(d.Card[0]!=0 || d.Card[1]!=2 || d.Pads[0].Status(12000)!="Idle") return 2;
        d.Pads[0].Update(false,a,100,true);
        d.Arrange(100);
        if(d.Pads[0].State.Buttons!=0 || d.Pads[0].Status(100)!="Disconnected" || d.Card[1]!=2) return 3;
        d.Pads[0].Update(true,a,200,true);
        d.Pads[1].Update(true,b,200,true);
        d.Arrange(200);
        if(d.Card[0]!=0 || d.Card[1]!=2) return 4;
        d.Pads[1].Update(false,b,300,true);
        d.Arrange(300);
        using(var image=new Bitmap(1440,810))
        using(var g=Graphics.FromImage(image)) {
            d.Draw(g,image.Width,image.Height,300);
            image.Save(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"preview.png"),ImageFormat.Png);
        }
        b.Buttons=48;
        d.Pads[2].Update(true,b,400,true);
        if(d.Arrange(1899) || !d.Arrange(1900)) return 5;
        d.Pads[2].Update(true,b,1901,false);
        if(d.Arrange(3500)) return 6;
        var q=new Input.Report { Packet=10, LX=7849, RY=-8689, LT=30, RT=30, Buttons=0x0c00 };
        d.Pads[1].Update(true,q,3600,true);
        if(d.Pads[1].Active) return 7;
        q.LX++; q.RY--;
        d.Pads[1].Update(true,q,3700,true);
        if(!d.Pads[1].Left || !d.Pads[1].Right || !d.Pads[1].Active) return 8;
        q.LX=q.LY=short.MinValue;
        d.Pads[1].Update(true,q,3800,true);
        if(!d.Pads[1].Left) return 9;
        q=new Input.Report { Packet=11, RT=31 };
        d.Pads[1].Update(true,q,3900,true);
        if(!d.Pads[1].Active) return 10;
        q=new Input.Report { Packet=12, Buttons=16 };
        d.Pads[1].Update(true,q,4000,true);
        d.Pads[3].Update(true,q,4000,true);
        if(d.Arrange(4000) || d.Card[0]!=1 || d.Card[1]!=3) return 11;
        q.Buttons=48;
        d.Pads[0].Update(true,q,4100,true);
        if(d.Arrange(4100) || d.Card[0]!=1 || d.Card[1]!=3) return 12;
        return d.Arrange(5600) ? 0 : 13;
    }
    [STAThread] static int Main(string[] args) {
        if(args.Length!=0) return args[0]=="--self-test"?Test():7;
        Application.EnableVisualStyles();
        Application.Run(new ControllerCheck());
        return 0;
    }
}
