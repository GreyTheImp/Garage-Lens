using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Diagnostics;
using System.Linq;
using System.Collections.Generic;


internal class Launcher:Form{
    readonly Color ink=Color.FromArgb(250,248,245),gold=Color.FromArgb(228,204,164),sub=Color.FromArgb(193,192,189),pink=Color.FromArgb(225,143,127),panel=Color.FromArgb(44,45,48);
    readonly ComboBox paths=new ComboBox();
    readonly Label caption=new Label(),info=new Label(),model=new Label(),status=new Label(),notice=new Label();
    readonly Button browse=new Button(),scan=new Button(),install=new Button(),remove=new Button(),framework=new Button();
    readonly ProgressBar bar=new ProgressBar();
    Image hero=Image.FromStream(Setup.Resource("car"));
    bool busy,canInstallVise;
    string current="";
    Setup.Release latest;
    internal Func<string,string> DisplayPath=p=>p;
    string Folder{get{return paths.SelectedItem as string??"";}}
    void Place(Control c,int x,int y,int w,int h,float size,bool bold,Color color){
        c.Bounds=new Rectangle(x,y,w,h);c.Font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
        c.ForeColor=color;c.BackColor=BackColor; Controls.Add(c);
        var label=c as Label;if(label!=null){label.TextAlign=ContentAlignment.MiddleLeft;label.AutoEllipsis=true;}
    }
    void Btn(Button b,int x,int y,int w,int h,Color bg,Color fg,Action act){
        Place(b,x,y,w,h,14,true,fg);b.FlatStyle=FlatStyle.Flat;b.FlatAppearance.BorderSize=0;b.BackColor=bg;b.Cursor=Cursors.Hand;
        b.Paint+=(sender,e)=>{
            if(b.Enabled)return;
            e.Graphics.Clear(panel);
            TextRenderer.DrawText(e.Graphics,b.Text,b.Font,b.ClientRectangle,Color.FromArgb(160,158,153),
                TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine);
        };
        b.Click+=(o,e)=>{if(!busy)act();};
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);var g=e.Graphics;g.InterpolationMode=InterpolationMode.HighQualityBicubic;
        // The photo and its left edge share the same studio lighting.
        using(var bg=new LinearGradientBrush(new Rectangle(0,0,818,220),
            Color.FromArgb(229,226,223),Color.FromArgb(190,185,183),90f))
            g.FillRectangle(bg,0,0,818,220);
        g.DrawImage(hero,new Rectangle(318,0,500,220));
        using(var fade=new LinearGradientBrush(new Rectangle(317,0,66,221),
            Color.FromArgb(209,205,202),Color.Transparent,0f))
            g.FillRectangle(fade,317,0,65,220);
        using(var wash=new LinearGradientBrush(new Rectangle(0,0,320,220),
            Color.FromArgb(244,242,239),Color.FromArgb(209,205,202),0f))
            g.FillRectangle(wash,0,0,319,220);
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
        using(var dark=new SolidBrush(BackColor))
        using(var title=new Font("Segoe UI",42,FontStyle.Bold,GraphicsUnit.Pixel))
        using(var eyebrow=new Font("Segoe UI",14,FontStyle.Bold,GraphicsUnit.Pixel))
        using(var body=new Font("Segoe UI",15,GraphicsUnit.Pixel)){
            g.DrawString("S C O O T E R   B R O S",eyebrow,dark,35,42);
            g.DrawString("Garage Lens",title,dark,29,68);
            g.DrawString("Version "+Setup.Version+" beta    /    Windows x64",body,dark,34,139);
            g.DrawString("GTA VI  1.0.2.1",body,dark,34,163);
        }
        using(var p=new Pen(gold))g.DrawLine(p,0,220,818,220);
        using(var p=new Pen(panel))g.DrawLine(p,36,448,782,448);
    }
    internal Launcher(string initial){
        BackColor=Color.FromArgb(23,24,26);Text="Garage Lens   /   Setup";DoubleBuffered=true;
        AutoScaleMode=AutoScaleMode.None;ClientSize=new Size(818,591);StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;AllowDrop=true;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        Place(caption,35,233,520,30,20,true,ink);
        Place(info,36,266,748,25,14,false,sub);
        Place(paths,36,307,495,38,16,false,ink);
        paths.DropDownStyle=ComboBoxStyle.DropDownList;paths.FlatStyle=FlatStyle.Flat;paths.BackColor=panel;
        paths.DrawMode=DrawMode.OwnerDrawFixed;paths.ItemHeight=29;
        paths.DrawItem+=(sender,args)=>{
            bool highlight=(args.State&DrawItemState.Selected)!=0 && paths.DroppedDown;
            using(var bg=new SolidBrush(highlight?gold:panel))args.Graphics.FillRectangle(bg,args.Bounds);
            var item=args.Index<0?"":paths.Items[args.Index].ToString();
            var rect=Rectangle.Inflate(args.Bounds,-7,0);
            TextRenderer.DrawText(args.Graphics,DisplayPath(item),paths.Font,rect,highlight?BackColor:ink,
                TextFormatFlags.SingleLine|TextFormatFlags.VerticalCenter|TextFormatFlags.PathEllipsis|TextFormatFlags.NoPrefix);
        };
        paths.DropDownWidth=720;paths.DropDownHeight=200;paths.SelectedIndexChanged+=(s,e)=>RefreshState();
        Btn(browse,543,301,118,38,panel,ink,Choose);
        Btn(scan,669,301,113,38,panel,ink,Scan);
        Place(model,36,351,745,25,16,true,gold);
        Place(status,36,377,745,52,14,false,sub);
        bar.Bounds=new Rectangle(36,432,745,5);bar.Visible=false;Controls.Add(bar);
        Btn(framework,36,466,223,46,panel,gold,Framework);
        Btn(remove,400,466,155,46,panel,ink,()=>Run(true));
        Btn(install,565,466,217,46,gold,BackColor,()=>Run(false));
        Place(notice,36,527,747,49,13,false,sub);
        DragEnter+=(s,e)=>{if(!busy&&e.Data.GetDataPresent(DataFormats.FileDrop))e.Effect=DragDropEffects.Copy;};
        DragDrop+=(s,e)=>{if(!busy)Pick(((string[])e.Data.GetData(DataFormats.FileDrop))[0]);};
        FormClosing+=(s,e)=>{if(busy)e.Cancel=true;};
        SetLabels();
        if(!String.IsNullOrEmpty(initial))Pick(initial);else Shown+=(s,e)=>Scan();
    }
    void SetLabels(){
        browse.Text="Browse";scan.Text="Refresh";remove.Text="Uninstall";
        caption.Text="Choose your installation";

        info.Text="Select a detected folder or drop your port folder, launcher or runner .exe here.";
        notice.Text="413 studio portraits  •  Automatic matching in Scooter Bros  •  Your settings are preserved.\nReplaced files are backed up in GarageLens-Backups.";
        RefreshState();
    }
    void SetBusy(bool on){busy=on;foreach(var c in new Control[]{paths,install,browse,remove,scan,framework})c.Enabled=!on;bar.Visible=on;bar.Value=0;}
    void RefreshState(){
        var root=Folder;install.Enabled=remove.Enabled=false;
        current="";canInstallVise=false;framework.Text="VISE guide  ↗";framework.BackColor=panel;framework.ForeColor=gold;
        install.Text="Install";
        model.ForeColor=gold;model.Text="Waiting for a folder";
        status.Text="Requires VISE with Luau, HUD and game profile 1.0.2.1.";
        if(root=="")return;
        try{
            string exe=Setup.BuildLabel(root);
            bool exists=Setup.Installed(root);
            var host=Setup.ModRoot(root);
            string state=Setup.Disabled(root)?"Garage Lens disabled":exists?"Garage Lens detected":"New installation";
            model.Text=(exe??"—")+(host==root?"":"  /  "+Path.GetFileName(host))+"     /     "+state;
            string hostVersion;
            var msg=Setup.Check(root,false,out hostVersion);
            model.ForeColor=msg==null?gold:pink;
            status.Text=msg??("VISE"+(hostVersion==""?"":" "+hostVersion)+" and Luau detected. Garage Lens requires game profile 1.0.2.1.");
            install.Text=exists?"Update / repair":"Install Garage Lens";
            if(msg!=null&&msg.StartsWith(Setup.MissingVise,StringComparison.Ordinal)){
                string blocker=Setup.ViseBlock(root);
                if(blocker==null){
                    canInstallVise=true;framework.Text="Install VISE";framework.BackColor=gold;framework.ForeColor=BackColor;
                    status.Text="VISE is missing. Install the latest stable Windows bundle first, then choose Install Garage Lens.";
                }else status.Text=msg+"   "+blocker;
            }
            if((msg==null||msg==Setup.UpgradeNeeded)&&Setup.CanUpgrade(root,hostVersion)){
                current=hostVersion;
                canInstallVise=true;
                framework.Text=msg==null?"Check VISE updates":"Update VISE";
                if(latest!=null){
                    bool newer=new Version(latest.Number)>new Version(current);
                    framework.Text=newer?"Update VISE to "+latest.Number:"Check VISE updates";
                    status.Text="VISE "+current+" with Luau   •   "+(newer?"VISE "+latest.Number+" available. Settings will be preserved.":"Up to date.");
                }
            }
            install.Enabled=msg==null;
            remove.Enabled=exists&&Setup.Check(root,true)==null;
        }catch(Exception e){status.Text=e.Message;}
    }
    void ShowList(List<string> list,string prefer){
        paths.Items.Clear();paths.Items.AddRange(list.ToArray());
        int i=paths.FindStringExact(prefer);paths.SelectedIndex=i>=0?i:list.Count==1?0:-1;
        RefreshState();
        if(list.Count>1&&paths.SelectedIndex<0){
            model.Text=list.Count+" folders found. Choose one.";
            status.Text="Choose the folder used by your active port. Setup will only change the selected folder.";
        }
    }
    async void Scan(){
        string old=Folder;SetBusy(true);model.Text="Scanning…";
        try{var list=await Task.Run(()=>Setup.Discover());if(old!=""&&Directory.Exists(old)&&!list.Contains(old))list.Add(old);SetBusy(false);ShowList(list,old);
            try{
                latest=await Task.Run(()=>Setup.Lookup());
                if(!busy&&!IsDisposed&&Folder!=""&&current!="")RefreshState();
            }catch{ /* Keep offline installation and the manual retry available. */ }
        }
        catch(Exception e){SetBusy(false);RefreshState();status.Text=e.Message;}
    }
    void Pick(string path){
        try{var found=Setup.Find(path,false);if(found.Count==0)found=Setup.Find(path,true);
            ShowList(found,"");
            if(found.Count==0){
                model.Text="No supported Windows runner found";model.ForeColor=pink;
                status.Text="Prepare your port first, close it, then choose the game runtime in bin, native or engine. Game data alone cannot load Garage Lens.";
            }}
        catch(Exception e){ShowList(new List<string>(),"");status.Text=e.Message;}
    }
    void Choose(){
        using(var dlg=new OpenFileDialog()){dlg.Filter="Windows (*.exe)|*.exe";dlg.Title="Choose the runner executable";if(dlg.ShowDialog(this)==DialogResult.OK)Pick(dlg.FileName);}
    }
    async void Framework(){
        if(!canInstallVise){
            try{Process.Start(new ProcessStartInfo(Setup.ViseUrl){UseShellExecute=true});}catch{status.Text=Setup.ViseUrl;}
            return;
        }
        var root=Folder;
        var from=current;
        SetBusy(true);model.Text="Checking the latest stable VISE release…";status.Text=root;
        try{
            var release=await Task.Run(()=>Setup.Lookup());
            latest=release;
            bool update=from!="";
            if(update&&new Version(from)>=new Version(release.Number)){
                SetBusy(false);RefreshState();return;
            }
            string action=update?"Update VISE "+from+" to ":"Install VISE ";
            string prompt=action+release.Number+" in this folder?\n\n"+root+
                "\n\nOfficial Windows bundle from github.com/letilav0/VISE ("+(release.Size/1000000.0).ToString("F1")+" MB). "+
                (release.Number!=Setup.Baseline.Number?"Setup also checks the matching SDK header. ":"")+
                (update?"Setup also downloads the previous bundle to verify existing files. It backs up replaced files and keeps your settings.":
                "Installs the core, XInput proxy, Luau, profiles and licenses. VISE can load other plugins in this folder. Continue only if you trust them.")+
                "\n\nSetup verifies SHA-256 and the game profile. In-game compatibility is not guaranteed. Uninstalling Garage Lens leaves VISE in place.";
            if(MessageBox.Show(this,prompt,"Garage Lens  /  VISE",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes){
                SetBusy(false);RefreshState();return;
            }
            model.Text="Downloading and verifying VISE "+release.Number+"…";
            Action<int> report=n=>BeginInvoke(new Action(()=>bar.Value=n));
            Action<Setup.Release> installHost=r=>Setup.InstallVise(root,r,Setup.Fetch(r,n=>report(n*(update?50:75)/100)),from,report);
            bool retry=false;
            try{await Task.Run(()=>installHost(release));}
            catch(Setup.UnsupportedHost e){
                if(!Setup.OfferBaseline(from,release.Number))throw;
                string fallback=e.Message+"\n\nNo files changed. Download and install VISE "+Setup.Baseline.Number+
                    " from GitHub instead? This version passed offline checks.\n\n"+root;
                if(MessageBox.Show(this,fallback,"VISE compatibility",MessageBoxButtons.YesNo,MessageBoxIcon.Warning,
                    MessageBoxDefaultButton.Button2)!=DialogResult.Yes){SetBusy(false);RefreshState();return;}
                release=Setup.Baseline;
                model.Text="Verifying VISE "+release.Number+"…";
                retry=true;
            }
            if(retry)await Task.Run(()=>installHost(release));
            SetBusy(false);RefreshState();
            if(install.Enabled)status.Text="VISE "+release.Number+" ready. Choose "+install.Text+" to finish.";
        }catch(Exception ex){SetBusy(false);RefreshState();status.Text=ex.Message;model.ForeColor=pink;
            MessageBox.Show(this,ex.Message+"\n\nOfficial download\n"+Setup.ViseUrl, "VISE installation stopped", MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    }
    async void Run(bool del){
        var root=Folder;
        if(MessageBox.Show(this,(del?"Remove matching files and keep settings?":(Setup.Installed(root)?"Update or repair":"Install")+" Garage Lens "+Setup.Version+" beta in this folder?")+"\n\n"+Setup.ModRoot(root)+
           (!del&&Setup.Disabled(root)?"\n\nDisabled components will stay disabled. Enable both files in your mod manager to play.":""),Text,MessageBoxButtons.OKCancel,MessageBoxIcon.Question)!=DialogResult.OK)return;
        SetBusy(true);model.Text="Checking files…";status.Text=root;
        try{
            var result=await Task.Run(()=>Setup.Apply(root,del,n=>BeginInvoke(new Action(()=>bar.Value=n))));
            SetBusy(false);RefreshState();status.Text=result;
        }catch(Exception e){SetBusy(false);RefreshState();status.Text=e.Message;model.ForeColor=pink;}
    }
    [STAThread] public static int Main(string[] args){
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Launcher(args.Length==1?args[0]:null));return 0;
    }
}
