using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using System.Text;
using System.Collections.Generic;
using System.Web.Script.Serialization;

internal static class Tests {
    static int count;
    static void Assert(bool ok,string name){
        if(!ok)throw new Exception(name);
        count++;
    }
    static string Make(string dir,string name,string value="sample"){
        var f=Path.Combine(dir,name);
        Directory.CreateDirectory(Path.GetDirectoryName(f));
        if(name.EndsWith(".exe",StringComparison.OrdinalIgnoreCase)&&value=="sample"){
            using(var w=new BinaryWriter(File.Create(f))){
                w.Write((ushort)0x5A4D);w.BaseStream.Position=0x3C;w.Write(64);
                w.Write(0x4550);w.Write((ushort)0x8664);
            }
        }else File.WriteAllText(f,value);
        return f;
    }
    static string Manifest(string version){
        return new JavaScriptSerializer().Serialize(new{
            schema="vise.bundle_manifest.v1",version=version,target_build="1.0.2.1",platform="windows-x64",
            abi="1.1",entry_proxy="xinput1_4.dll",core_library="vise_core.dll",bundled_plugins=new[]{"plugins/vise-luau.asi"}
        });
    }
    static void Host(string dir){
        foreach(string f in new[]{"vise_core.dll","xinput1_4.dll","plugins/vise-luau.asi"})Make(dir,f);
        Make(dir,"vise.ini","[vise]\nenable_overlay = true\n");
        Make(dir,"vise-bundle.json",Manifest("0.5.0"));
        Make(dir,"profiles/1.0.2.1.json","{\"build\":\"1.0.2.1\",\"pe_image_size\":184995840,\"coff_timestamp\":\"0x6AF783D4\"}");
        Make(dir,"profiles/natives.1.0.2.1.json",new JavaScriptSerializer().Serialize(new{
            build="1.0.2.1",natives=new[]{
                new{name="UIEVENTS::EVENTS_UI_PEEK_MESSAGE",hash="0x0D8086C86FDC8EFC",rva="0x044CCBA0"},
                new{name="UIEVENTS::_EVENTS_UI_NOTIFY_ARRAY_ADDED_AT",hash="0x8B6E7A69382F1CE0",rva="0x044CC680"},
                new{name="VEHICLE::GET_MAKE_NAME_FROM_VEHICLE_MODEL",hash="0x0ED48AFE8A2DE9E3",rva="0x04A83FD0"},
                new{name="VEHICLE::_GET_VEHICLE_MAKE_TEXT_FROM_MODEL",hash="0x9226881282A84EA0",rva="0x04A86960"},
                new{name="VEHICLE::_GET_VEHICLE_MODEL_FROM_ITEM",hash="0x745232A5EAF4CDBF",rva="0x04A86CA0"}
            }
        }));
    }
    static void Reject(Action action,string label){
        try{action();}catch(InvalidDataException){count++;return;}catch(IOException){count++;return;}
        throw new Exception("Unexpected success: "+label);
    }
    static void TestPorts(string root){
        // Fixtures represent Windows layouts, not in-game compatibility claims.
        var redirects=new Dictionary<string,string>{
            {"dilih-stable.exe","bin/larp.exe"},{"Bandaid.exe","bin/larp.exe"},
            {"GimzzyLarp.exe","bin/larp.exe"},{"GoldenHour.exe","bin/larp.exe"},
            {"Darp.exe","bin/darp-core.exe"},{"Nerr Launcher.exe","runtime/bin/larp.exe"},
            {"GhostX-Launcher.exe","bin/ghostx-engine.exe"},{"vcrr-launcher.exe","bin/vcrr.exe"},
            {"larp-launcher.exe","bin/larp-znver5.exe"},{"KXR.exe","bin/kxr37-n7.exe"},
            {"Triple-J Launcher.exe","bin/larp.exe"},{"sas-launcher.exe","bin/larp.exe"},
            {"larp-frontier.exe","bin/larp.exe"},{"Delusion.exe","bin/larp.exe"},
            {"jbox-launcher.exe","jbox.exe"},{"JHXlauncher.exe","bin/JHX.exe"},
            {"Nerr.exe","runtime/bin/larp.exe"},{"Bloody.exe","files/bin/bloody-game.exe"},
            {"Visix.exe","VisixHustler/native/darner.exe"},{"SHI8.exe","engine/native/shi8-game.exe"},
            {"HustlerAMD.exe","amd/hustler.exe"},{"beer-launcher.exe","bin/beer.exe"},
            {"sunset-launcher.exe","sunset.exe"},{"LARP-Vega.exe","Vega/Stable/vodka-sync56v10.exe"},
            {"cnf-mods.exe","bin/cnf.exe"}
        };
        foreach(var pair in redirects){
            string dir=Path.Combine(root,Path.GetFileNameWithoutExtension(pair.Key));
            string launcher=Make(dir,pair.Key);
            Assert(Setup.Find(launcher,false).Count==0,"never install into "+pair.Key);
            string target=Path.GetDirectoryName(Make(dir,pair.Value));
            Assert(Setup.Find(launcher,false).Single()==target&&Setup.Executable(target)==Path.GetFileName(pair.Value),
                "resolve "+pair.Key);
        }
        var kxr=Path.Combine(root,"KXR");
        var opt=Path.GetDirectoryName(Make(kxr,"bin/OptiScalerRuntime/kxr37-n7.exe"));
        Assert(new HashSet<string>(Setup.Find(kxr,true)).SetEquals(new[]{opt,Path.Combine(kxr,"bin")}),"KXR runtime choice");
        Make(kxr,".update-rollback/before/bin/larp.exe");
        Make(kxr,"GarageLens-Backups/bin/larp.exe");
        Assert(Setup.Find(kxr,true).Count==2,"ignore backups");
        var yotikz=Make(root,"Yotikz/Yotikz.exe");
        string engine=Path.GetDirectoryName(Make(root,"Yotikz/bin/yotikz.exe"));
        Assert(Setup.Find(yotikz,false).Single()==engine,"same-name launcher");
        Make(root,"LARPSLOP/larpslop.exe");Make(root,"LARPSLOP/larp.exe");
        Assert(Setup.Executable(Path.Combine(root,"LARPSLOP"))=="larp.exe","co-located GUI");

        var raw=Path.Combine(root,"Game files");
        var arm=Make(root,"ARM64EC/gdk-run.exe");
        using(var output=new BinaryWriter(File.OpenWrite(arm))){output.BaseStream.Position=68;output.Write((ushort)0xA641);}
        Assert(Setup.Find(arm,false).Count==0,"skip ARM64EC builds");
        Make(raw,"game_scarlett_master.exe");Make(raw,"bin/unknown.exe");Make(raw,"bin/SDL3.dll");
        Make(raw,"bin/shader_tune_table.json");
        Assert(Setup.Find(raw,true).Count==0,"never infer a runner in game data");
        var renamed=Path.Combine(root,"Custom");
        var file=Make(renamed,"bin/port.exe");
        Make(renamed,"bin/dxc.exe");Make(renamed,"bin/vc_redist.x64.exe");
        Assert(Setup.Find(file,false).Count==0,"generic executable needs evidence");
        Make(renamed,"larp.toml");
        Assert(Setup.Find(renamed,false).Single()==Path.GetDirectoryName(file),"parent runner configuration");
        Make(renamed,"bin/archive.rpf");
        Assert(Setup.Find(renamed,false).Count==0,"ignore archives");
        var fork=Path.Combine(root,"New fork");
        Make(fork,"custom-engine.exe");Host(fork);
        Assert(Setup.Check(fork,false)==null,"host identifies renamed runtime");
        Make(fork,"another.exe");
        Assert(Setup.Executable(fork)==null,"ambiguous runtime even with host");
        foreach(var skip in new[]{"QuicksilverVI.exe","kelvaroq.exe","larp-setup.exe","larpgpufixer.exe","larp-config.exe",
            "tequila-native.exe","darner-native.exe","tequila-launcher.exe","larp-baker.exe","larp-convert.exe",
            "larp-shader-baker.exe","jbox-native-make.exe","vodka-native.exe","shi8-native.exe","shiraz-native-start.exe"}){
            string dir=Path.Combine(root,"Ignore-"+skip);
            Make(dir,skip);Make(dir,"SDL3.dll");Make(dir,"shader_tune_table.json");
            Assert(Setup.Executable(dir)==null,"skip "+skip);
        }
        var app=Path.Combine(root,"AppData");
        var workspace=Path.Combine(root,"Libraries");
        var json=new JavaScriptSerializer();
        Make(app,"AmericasLauncher/config.json",json.Serialize(new{CustomRunnersDir=workspace}));
        Make(app,"ViceLauncher/settings.json",json.Serialize(new{WorkspaceRoot=workspace}));
        Make(app,"VILauncher/settings.json",json.Serialize(new{install_dir=workspace}));
        var vodka=Make(workspace,"custom/vodka-rdna.exe");
        var tequila=Make(workspace,"external/tequila.exe");
        Make(app,"app.tequila.launcher/launcher-config.json",json.Serialize(new{paths=new{larpExe=tequila}}));
        Make(app,"app.skuza.vodka/launcher-config.json",json.Serialize(new{paths=new{larpExe=vodka}}));
        string[] expected={workspace,Path.Combine(workspace,"sources"),Path.Combine(workspace,"target"),Path.GetDirectoryName(vodka),Path.GetDirectoryName(tequila)};
        Assert(!expected.Except(Setup.LauncherLocations(app)).Any(),"custom launcher paths");
        Make(app,"AmericasLauncher/config.json","{invalid");
        Make(app,"ViceLauncher/settings.json",json.Serialize(new{WorkspaceRoot=@"\\remote\mod"}));
        Make(app,"VILauncher/settings.json",json.Serialize(new{install_dir="../custom"}));
        Make(app,"app.skuza.vodka/launcher-config.json","{}");
        Make(app,"app.tequila.launcher/launcher-config.json","{}");
        Assert(Setup.LauncherLocations(app).All(dir=>dir.StartsWith(app+"\\")),"invalid launcher preferences ignored");
        var vi=Path.Combine(app,"VILauncher");
        Make(vi,"target/fork/target/diag/larp.exe");
        Assert(Setup.Find(vi,true).Single()==Path.Combine(vi,@"target\fork\target\diag"),"VI Launcher target");
        using(var car=Setup.Resource("car"))
        using(var buffer=new MemoryStream()){
            car.CopyTo(buffer);
            Assert(buffer.ToArray().SequenceEqual(File.ReadAllBytes("plugins/GarageLens/portraits/vitello.png")),"Vitello banner");
        }
        Console.WriteLine("PASS {0} launcher redirects, custom paths and exclusions",redirects.Count);
    }
    static void TestNative(string root){
        string launcher=Make(root,"tequila-launcher.exe");
        Make(root,"tequila.exe");Make(root,"native/tequila-native.exe");
        Assert(Setup.Find(launcher,false).Single()==root,"maker alone is not a native game");
        string native=Path.GetDirectoryName(Make(root,"native/tequila.exe"));
        Assert(Setup.Find(launcher,false).SequenceEqual(new[]{root,native}),"both Tequila modes");
        Assert(Setup.BuildLabel(root).Contains("Classic")&&Setup.BuildLabel(native).Contains("Native"),"Tequila labels");
        Host(root);
        Assert(Setup.Check(native,false).Contains("parent")&&Setup.ViseBlock(native)!=null,"shared Tequila host");
        Host(native);
        var asi=Make(native,"plugins/.disabled/GarageLens.asi");
        var script=Make(native,"scripts/.disabled/GarageLens.luau");
        Setup.Apply(native,false,n=>{});
        Assert(Setup.Installed(native)&&Setup.Disabled(native)&&!Setup.Installed(root),"native only, disabled state preserved");
        Assert(!File.Exists(Path.Combine(native,"plugins/GarageLens.asi"))&&!File.Exists(Path.Combine(native,"scripts/GarageLens.luau"))
            &&File.ReadAllText(script).Contains("GLNative:begin")&&new FileInfo(asi).Length>10000,"updated both disabled components");
        Setup.Apply(native,true,n=>{});
        Assert(!Setup.Installed(native)&&!File.Exists(script),"remove disabled pair");
        Make(root,"vise.ini","[vise]\nplugins_dir = custom");
        Assert(Setup.Check(root,false).Contains("Custom"),"do not write to inactive plugin paths");
        foreach(var sub in new[]{"vise","script-host"}){
            string bin=Path.Combine(root,sub+"-test","bin");
            Make(bin,"larp.exe");
            string nested=Path.Combine(bin,sub);
            Host(nested);File.Delete(Path.Combine(nested,"xinput1_4.dll"));
            Assert(Setup.Check(bin,false)==null&&Setup.ViseBlock(bin)!=null&&!Setup.CanUpgrade(bin,"0.5.0"),"integrated VISE");
            Setup.Apply(bin,false,n=>{});
            Assert(File.Exists(Path.Combine(nested,"scripts/GarageLens.luau"))&&File.Exists(Path.Combine(nested,"plugins/GarageLens.asi"))
                &&!Directory.Exists(Path.Combine(bin,"plugins")),"integrated destination");
            Setup.Apply(bin,true,n=>{});
            Assert(!Setup.Installed(bin)&&File.Exists(Path.Combine(nested,"vise_core.dll")),"integrated uninstall");
            Host(bin);Reject(()=>Setup.Apply(bin,false,n=>{}),"ambiguous hosts");
        }
        Console.WriteLine("PASS native and shared hosts, disabled pair, integrated installs and removal");
    }
    static void TestMultiRuntime(string root,Setup.Release release,byte[] data){
        var selected=Path.Combine(root,@"bin\OptiScalerRuntime");
        var sibling=Path.Combine(root,"bin");
        using(var w=new Launcher(Path.Combine(root,"KXR.exe"))){
            w.Opacity=0;w.ShowInTaskbar=false;w.Show();w.Refresh();
            var choices=w.Controls.OfType<ComboBox>().Single();
            Assert(choices.Items.Count==2&&choices.SelectedIndex==-1,"no implicit runtime selection");
            choices.SelectedItem=Path.GetFullPath(selected);
            Assert(w.Controls.OfType<Button>().Any(b=>b.Text=="Install VISE"&&b.Enabled)&&
                   w.Controls.OfType<Label>().Any(l=>l.Text.Contains("KXR · OptiScaler")),"active KXR runtime identified");
            w.Close();
        }
        Setup.InstallVise(selected,release,data,"",n=>{});
        Setup.Apply(selected,false,n=>{});
        Assert(Setup.Installed(selected)&&Setup.Check(selected,false)==null,"selected runtime installed");
        foreach(var other in new[]{root,sibling})
            Assert(!Directory.Exists(Path.Combine(other,"plugins"))&&!Directory.Exists(Path.Combine(other,"scripts"))&&
                   !File.Exists(Path.Combine(other,"vise_core.dll")),"other runtime left untouched");
        Setup.Apply(selected,true,n=>{});
        Assert(!Setup.Installed(selected)&&Setup.Check(selected,false)==null,"uninstall keeps selected host");
        Console.WriteLine("PASS isolated install and removal in a two-runtime package");
    }
    static void TestCnf(string root,Setup.Release release,byte[] data){
        var manager=Make(root,"cnf-mods.exe");
        var launch=Make(root,"launch.cmd");
        var bin=Path.GetDirectoryName(Make(root,"bin/cnf.exe"));
        var loader=Make(bin,"avrt.dll");
        Make(bin,"cnf-loader/placeholder.dll");
        Make(bin,"SDL3.dll");
        Make(bin,"cnf-mods.exe");
        Assert(Setup.Find(manager,false).Single()==bin&&Setup.Find(launch,false).Single()==bin,"CNF package and manager select bin");
        Assert(Setup.BuildLabel(bin)=="CNF  /  cnf.exe"&&Setup.ViseBlock(bin)==null,"CNF without VISE");
        Setup.InstallVise(bin,release,data,"",n=>{});
        string version;
        Assert(Setup.Check(bin,false,out version)==null&&version==release.Number,"CNF Windows bundle");
        var luau=Path.Combine(bin,"plugins/vise-luau.asi");
        var disabled=Path.Combine(bin,"plugins/.disabled/vise-luau.asi");
        Directory.CreateDirectory(Path.GetDirectoryName(disabled));
        File.Move(luau,disabled);
        Assert(Setup.Check(bin,false).Contains("Luau is disabled")&&Setup.ViseBlock(bin)!=null,"CNF respects disabled Luau");
        File.Move(disabled,luau);
        var ini=Make(bin,"plugins/GarageLens/GarageLens.ini","[Preview]\nLeftPercent=23");
        var extra=Make(bin,"plugins/.disabled/vise-mnk.asi","disabled");
        Setup.Apply(bin,false,n=>{});
        Assert(Setup.Installed(bin)&&File.Exists(Path.Combine(bin,"scripts/GarageLens.luau"))&&
            !Directory.Exists(Path.Combine(root,"plugins"))&&!Directory.Exists(Path.Combine(root,"scripts")),"CNF only updates bin");
        Assert(File.ReadAllText(ini).Contains("LeftPercent=23")&&File.ReadAllText(extra)=="disabled"&&
            File.ReadAllText(loader)=="sample","CNF manager, loader and settings preserved");
        Setup.Apply(bin,true,n=>{});
        Assert(!Setup.Installed(bin)&&Setup.Check(bin,false)==null,"CNF removal preserves VISE");
        Host(root);
        Assert(Setup.Find(root,false).Single()==bin,"never mistake cnf-mods for the game, even with host files");
        Console.WriteLine("PASS CNF package, active bin, disabled components, install and removal on VISE {0}",version);
    }
    static void TestReleases(){
        var header=File.ReadAllText("source/vise.h");
        Setup.CheckHeader(header.Replace("} vise_host_api_v1;","int appended; } vise_host_api_v1;"));
        Reject(()=>Setup.CheckHeader(header.Replace("VISE_ABI_MAJOR 1","VISE_ABI_MAJOR 2")),"new SDK major");
        Reject(()=>Setup.CheckHeader(header.Replace("*register_tick","*different")),"host ABI changed");
        Reject(()=>Setup.CheckHeader(header.Replace("*draw_canvas","*different")),"HUD ABI changed");
        Assert(Setup.OfferBaseline("","1.3.0")&&Setup.OfferBaseline("0.9.7","1.3.0")&&
            Setup.OfferBaseline("1.2.0","1.3.0")&&!Setup.OfferBaseline(Setup.Baseline.Number,"1.3.0")&&!Setup.OfferBaseline("1.3.0","1.4.0")
            &&!Setup.OfferBaseline("",Setup.Baseline.Number),"fallback never downgrades");
        var r=new Setup.Release{Number="1.10.2"};
        var asset=new{name=r.Bundle+".zip",browser_download_url=r.Url,state="uploaded",size=12345,digest="sha256:"+new string('a',64)};
        var json=new JavaScriptSerializer().Serialize(new{tag_name="v1.10.2",draft=false,prerelease=false,assets=new[]{asset}});
        Assert(Setup.ParseRelease(Encoding.UTF8.GetBytes(json)).Number==r.Number,"future stable");
        foreach(string bad in new[]{json.Replace("false","true"),json.Replace("github.com","example.org"),
            json.Replace("sha256:","md5:"),json.Replace("12345","-1"),json.Replace("Runner-Bundle","Developer-SDK")})
            Reject(()=>Setup.ParseRelease(Encoding.UTF8.GetBytes(bad)),"unsafe release");
    }
    static void TestUpgrade(string dir,Setup.Release release,byte[] data,string prior){
        Make(dir,"vodka.exe");
        var old=Setup.Lookup(prior);
        var previous=Setup.Unpack(old,Setup.Fetch(old,n=>{}));
        foreach(var pair in previous){
            if(pair.Key=="plugins/vise-console.asi")continue;
            var dst=Make(dir,pair.Key);
            File.WriteAllBytes(dst,pair.Value);
        }
        string ini=Make(dir,"vise.ini","[vise]\nenable_overlay=true\n; preserve\n");
        string other=Make(dir,"plugins/custom.asi","untouched");
        string tracker=Make(dir,".vise-install-manifest.json","{\"schema\":\"vise.installer_manifest.v1\",\"installed_files\":[\"custom\"],\"file_hashes\":{\"custom\":\"keep\"}}");
        string proxy=Make(dir,"xinput1_4.dll","different");
        var files=Setup.Unpack(release,data);
        Reject(()=>Setup.ApplyVise(dir,release,files,old.Number,previous,n=>{}),"unknown proxy");
        Assert(File.ReadAllText(proxy)=="different","custom proxy retained");
        File.WriteAllBytes(proxy,previous["xinput1_4.dll"]);
        var snapshot=Directory.GetFiles(dir,"*",SearchOption.AllDirectories).ToDictionary(p=>p,p=>File.ReadAllBytes(p));
        bool interrupted=false;
        Reject(()=>Setup.ApplyVise(dir,release,files,old.Number,previous,n=>{if(n==100){interrupted=true;throw new IOException("interrupt");}}),"rollback");
        Assert(interrupted&&snapshot.All(p=>p.Value.SequenceEqual(File.ReadAllBytes(p.Key))),"restore complete old host");
        Setup.InstallVise(dir,release,data,old.Number,n=>{});
        string actual;
        Assert(Setup.Check(dir,false,out actual)==null&&actual==release.Number,"upgraded host");
        Assert(File.ReadAllText(ini).Contains("preserve")&&File.ReadAllText(other)=="untouched","keep user settings and mods");
        Assert(File.ReadAllText(tracker).Contains(release.Bundle)&&File.ReadAllText(tracker).Contains("keep"),"update official tracking");
        Assert(File.ReadAllBytes(Path.Combine(dir,"plugins/vise-menu.asi")).SequenceEqual(files["plugins/vise-menu.asi"]),"keep existing official menu current");
        Assert(!File.Exists(Path.Combine(dir,"plugins/vise-console.asi")),"do not activate disabled console");
        Reject(()=>Setup.InstallVise(dir,release,data,release.Number,n=>{}),"same version");
        Reject(()=>Setup.InstallVise(dir,release,data,"99.0.0",n=>{}),"downgrade");
        Console.WriteLine("PASS VISE {0} -> {1}, modified proxy, rollback and backup",old.Number,release.Number);
    }
    static void Preview(string dir,bool ready){
        using(var w=new Launcher(dir)){
            w.Opacity=0;w.ShowInTaskbar=false;w.FormBorderStyle=FormBorderStyle.None;
            w.ClientSize=new Size(818,591);w.DisplayPath=path=>ready?@"C:\Games\vodka":@"C:\Games\LarpSandwich\bin";w.Show();w.Refresh();
            using(var bmp=new Bitmap(w.ClientSize.Width,w.ClientSize.Height)){
                w.DrawToBitmap(bmp,w.ClientRectangle);
                bmp.Save(ready?"build/installer.png":"build/vise.png",System.Drawing.Imaging.ImageFormat.Png);
            }
            var buttons=w.Controls.OfType<Button>();
            Assert(buttons.Single(c=>c.Text=="Install Garage Lens").Enabled==ready,"mod button");
            Assert(buttons.Any(c=>c.Text=="Install VISE"&&c.Enabled)==!ready,"VISE button");
            if(ready)Assert(buttons.Any(c=>c.Text=="Check VISE updates"&&c.Enabled),"check for updates");
            w.Close();
        }
    }
    [STAThread] static int Main(){
        try {
            string baseDir=Path.GetFullPath("build/qa-"+Guid.NewGuid().ToString("N").Substring(0,8));
            int i=0;
            foreach(string name in new[]{"vodka.exe","bin/larp.exe","runtime/bin/larp-nerr.exe","target/release/victory.exe",
                "native/tequila.exe","tequila-0.8.1.exe","native/darner.exe","native/jbox-native.exe","native/shiraz-game.exe",
                "engine/shi8-engine.exe","engine/native/shi8-game.exe","bin/beer.exe","VisixHustler/native/darner.exe",
                "files/bin/bloody-game.exe","amd/hustler.exe","bin/larp-viking.exe","bin/sludgemu-runtime.exe",
                "build/diag/vicious.exe","build/release/vicious.exe","doomsday.exe","bin/yotikz.exe","sunset.exe",
                "vodka-continued.exe","cointosser.exe","fidelity-hustler.exe","bin/lmb.exe","bin/larp-mac.exe",
                "nomesh/vodka.exe","Vega/Stable/vodka-inair56.exe","winmac.exe","target/release/gdk-run.exe",
                "data/program/larp.exe","program/larp.exe","bin/vibox.exe","bin/jhx.exe","target/release/xmem.exe",
                "target/diag/revictory.exe","larp/bin/larpslop.exe","gimzzy.exe","bin/larp-zer0.exe","dilih/bin/dilih.exe",
                "jaxe/bin/jaxe.exe","vesper/vesper.exe","foxhound.exe","darner.exe","oceandrive.exe","vodka-rdna.exe","thanos-larp.exe",
                "engine/aura.exe","sousa/bin/SousaTrashBIN.exe","cnf-larp.exe","target/fast/kestrel-next.exe","target/dist/miniVI.exe","bin/LeonidaLarpCity.exe",
                "J-Box.exe","bin/CNF-Inevitable.exe","bin/cnf.exe","VCRR.exe","bin/DelusionFix.exe","bin/SAS larp.exe",
                "SomeRandomGame.exe","JHX.exe","VIKit.exe","Clancy.exe","DarlingLucia.exe","bin/victory-amd.exe",
                "revive-runtime.exe","bin/larp-more-better.exe","larp-battlemage.exe","Larp-Nerr.exe","larp-amd-refined.exe",
                "WIESZJAK.exe","Yotikz.exe","operation-native-larp.exe","Ryuki.exe","Project H4NN4H.exe","Rodrion VI.exe",
                "Vibox.exe","Viking.exe","GhostX.exe","Legend.exe","harp.exe","viking-engine.exe","larp-viking.1.0.exe",
                "build/ninja-release/bin/sludgemu.exe","sludgemu.exe","Legend-FAC.exe","dagorhir.exe",
                "bin/ghostx-engine.exe","bin/darp-core.exe","bin/kxr37-n7.exe","bin/OptiScalerRuntime/kxr37-n7.exe",
                "runtime/target/fast/larp.exe","target/x86_64-pc-windows-msvc/diag/victory.exe",
                "target/x86_64-pc-windows-gnu/dist/vibox.exe","translator/target/release/jbox.exe",
                "src/target/release/larp.exe","bin/vespera.exe","bin/larp-znver5.exe","vodka-znver5.exe",
                "bin/larp-v3.exe","engine/pengvin.exe","bin/vcrr.exe","versions/amd/victory-amd.exe",
                "builds/mini/fast/minixs.exe","runners/demo/engine/aura.exe","ports/next/app/bin/larp.exe",
                "ports/fork/game/foxhound.exe","sources/amd/target/x86_64-pc-windows-msvc/release/sousa.exe"}){
                string parent=Path.Combine(baseDir,"Game été "+(++i));
                var full=Make(parent,name);var folder=Path.GetDirectoryName(full);
                Assert(Setup.Find(parent,false).Single()==folder,name);
                Assert(Setup.Find(full,false).Single()==folder,"drop executable");
                Assert(Setup.Check(folder,false)!=null,"missing VISE");
                Host(folder);
                Assert(Setup.Check(folder,false)==null,"valid layout");
            }
            Assert(Setup.Find(baseDir,true).Count==i,"multiple builds");
            TestPorts(Path.Combine(baseDir,"Ports"));
            TestNative(Path.Combine(baseDir,"Tequila"));
            TestReleases();
            string sandwich=Path.Combine(baseDir,"LarpSandwich");
            var launcher=Make(sandwich,"LarpSandwich.exe");
            Make(sandwich,"BUILD.txt","LarpSandwich v0.1.6-beta - Windows x64");
            Assert(Setup.Find(sandwich,false).Count==0,"never install into launcher alone");
            string bin=Path.GetDirectoryName(Make(sandwich,"bin/larp.exe"));
            Assert(Setup.Find(launcher,false).Single()==bin&&Setup.Find(sandwich,true).Single()==bin,"LarpSandwich drop and scan");
            Assert(Setup.BuildLabel(bin).Contains("v0.1.6-beta"),"LarpSandwich build label");
            var renamed=Path.Combine(baseDir,"Fork/bin");
            Make(renamed,"newfork.exe");Make(renamed,"SDL3.dll");
            Assert(Setup.Executable(renamed)==null,"single marker insufficient");
            Make(renamed,"shader_tune_table.json");
            Assert(Setup.Executable(renamed)=="newfork.exe","marked fork");
            Make(renamed,"other.exe");
            Assert(Setup.Executable(renamed)==null,"ambiguous fork");
            string root=Path.Combine(baseDir,"Garage été");
            Make(root,"larp-launcher.exe");Make(root,"vodka-setup.exe");
            Assert(Setup.Find(root,false).Count==0,"ignore installers");
            Make(root,"vodka.exe");Directory.CreateDirectory(Path.Combine(root,"script-host"));
            Assert(Setup.Check(root,false)!=null,"integrated host");
            Host(root);Make(root,"vise.ini","[vise]\n;enable_overlay = true\nenable_overlay = false");
            Assert(Setup.Check(root,false)!=null,"disabled HUD");
            foreach(string ver in new[]{"0.5.0","0.5.2","0.6.0","0.6.2","0.7.0","0.8.0","0.9.0","0.9.7","0.10.0","1.0.0","1.2.0","1.2.6"}){
                Make(root,"vise-bundle.json",Manifest(ver));
                Make(root,"vise.ini","[vise]\ngame_tick = frame\n;enable_overlay = false\n[luau]\nmax_scripts = 32\n");
                string detected;
                Assert(Setup.Check(root,false,out detected)==null&&detected==ver,"default HUD "+ver);
                Make(root,"vise.ini","[vise]\nenable_overlay=true\nenable_overlay = 0 ; off\n[luau]\nenable_overlay = 1");
                Assert(Setup.Check(root,false)!=null,"respect explicit HUD opt-out "+ver);
            }
            foreach(string ver in new[]{"0.4.0","0.6.2-beta","0.6.2.0","invalid"}){
                Make(root,"vise-bundle.json",Manifest(ver));
                Make(root,"vise.ini","[vise]\nenable_overlay = 1");
                Assert(Setup.Check(root,false)!=null,"unverified "+ver);
            }
            Host(root);Make(root,"vise-bundle.json",Manifest("0.9.0").Replace("1.0.2.1","1.0.3.0"));
            Assert(Setup.Check(root,false)!=null,"wrong build");
            Make(root,"vise-bundle.json",Manifest("0.9.0").Replace("1.1","2.0"));
            Assert(Setup.Check(root,false)!=null,"wrong ABI major");
            Host(root);
            string map=Path.Combine(root,"profiles/natives.1.0.2.1.json");
            File.WriteAllText(map,File.ReadAllText(map).Replace("044CCBA0","044CCBA1"));
            Assert(Setup.Check(root,false)!=null,"changed native");
            Host(root);
            Make(root,"vise-bundle.json",Manifest("0.9.0"));
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            var clean=Path.Combine(baseDir,"Clean");
            Make(clean,"vodka.exe");
            Assert(Setup.ViseBlock(clean)==null,"VISE offered");
            Preview(sandwich,false);
            var release=Setup.Lookup();
            Setup.VerifySdk(release,true);
            byte[] data=Setup.Fetch(release,n=>{});
            if(release.Number==Setup.Baseline.Number)
                Assert(release.Digest==Setup.Baseline.Digest&&release.Size==Setup.Baseline.Size,"verified fallback pinned to release");
            data[0]^=1;
            try{Setup.InstallVise(clean,release,data,"",n=>{});throw new Exception("digest not checked");}catch(InvalidDataException){}
            Assert(Setup.ViseBlock(clean)==null,"reject changed download");
            data[0]^=1;
            try{Setup.InstallVise(clean,release,data,"",n=>{if(n>=90)throw new IOException("test");});throw new Exception("rollback not tested");}catch(IOException){}
            Assert(Setup.ViseBlock(clean)==null,"VISE rollback");
            Setup.InstallVise(clean,release,data,"",n=>{});
            Assert(Setup.Check(clean,false)==null&&Setup.ViseBlock(clean)!=null,"VISE ready");
            string stock=File.ReadAllText(Path.Combine(clean,"vise.ini")),actual;
            Assert(Setup.Check(clean,false,out actual)==null&&actual==release.Number,"official VISE bundle");
            Preview(clean,true);
            TestMultiRuntime(Path.Combine(baseDir,@"Ports\KXR"),release,data);
            TestCnf(Path.Combine(baseDir,"CNF"),release,data);
            foreach(var prior in new[]{"0.5.0","0.9.1","0.9.7","1.1.0","1.2.0"})
                TestUpgrade(Path.Combine(baseDir,"Upgrade-"+prior),release,data,prior);
            Assert(Setup.CanUpgrade(clean,actual),"available for future upgrades");
            Setup.Apply(clean,false,n=>{});
            Assert(File.ReadAllText(Path.Combine(clean,"vise.ini"))==stock,"keep stock INI");
            string carDir=Path.Combine(clean,"plugins/GarageLens");
            Assert(File.ReadAllText(Path.Combine(clean,"scripts/GarageLens.luau")).Contains("GLNative:begin"),"native script");
            Assert(File.ReadAllText(Path.Combine(carDir,"GarageLens.ini")).Contains("Standouts=1"),"auto matching on");
            Assert(Directory.GetFiles(Path.Combine(carDir,"portraits"),"*.png").Length==194,"original set");
            Assert(Directory.GetFiles(Path.Combine(carDir,"standouts"),"*.png").Length==15,"atlas set");
            Assert(File.Exists(Path.Combine(carDir,"badges.png")),"manufacturer marks");
            Assert(File.ReadAllText(Path.Combine(carDir,"Standouts.html")).Contains("standouts/atlas14.png"),"offline gallery");
            Assert(!File.Exists(Path.Combine(carDir,"aliases.txt")),"no OCR files in fresh installs");
            Assert(File.ReadAllBytes(Path.Combine(clean,"plugins/GarageLens.asi")).SequenceEqual(File.ReadAllBytes("plugins/GarageLens.asi")),"native binary");
            Console.WriteLine("Fresh installation at {0}",clean);
            var collision=Path.Combine(baseDir,"Other");
            Make(collision,"vodka.exe");var proxy=Make(collision,"xinput1_4.dll","other");
            try{Setup.InstallVise(collision,release,data,"",n=>{});throw new Exception("conflict");}catch(IOException){}
            Assert(File.ReadAllText(proxy)=="other","existing proxy protected");
            string unrelated=Make(root,"plugins/other.asi"),ini=Make(root,"plugins/GarageLens/GarageLens.ini","my settings"),
                aliases=Make(root,"plugins/GarageLens/aliases.txt","my aliases"),script=Path.Combine(root,"scripts/GarageLens.luau"),
                asi=Path.Combine(root,"plugins/GarageLens.asi"),tiles=Path.Combine(root,"plugins/GarageLens/portraits");
            int progress=0;
            Setup.Apply(root,false,n=>progress=n);
            Assert(progress==100&&File.Exists(asi)&&File.Exists(script)&&Directory.GetFiles(tiles,"*.png").Length==194,"installed");
            Setup.Apply(root,false,n=>{});
            var backups=Path.Combine(root,"GarageLens-Backups");
            Assert(!Directory.Exists(backups),"no redundant backup");
            File.WriteAllText(asi,"previous plugin");File.WriteAllText(script,"previous script");
            string sheet=Path.Combine(root,"plugins/GarageLens/standouts/atlas14.png");
            File.Delete(sheet);
            Setup.Apply(root,false,n=>{});
            Assert(File.Exists(sheet)&&File.ReadAllText(script).Contains("GLNative:begin"),"upgrade native script and repair atlas");
            Assert(Directory.GetFiles(backups,"GarageLens.asi",SearchOption.AllDirectories).Any(p=>File.ReadAllText(p)=="previous plugin"),"ASI backup");
            Assert(Directory.GetFiles(backups,"GarageLens.luau",SearchOption.AllDirectories).Any(p=>File.ReadAllText(p)=="previous script"),"script backup");
            Assert(File.ReadAllText(ini)=="my settings"&&File.ReadAllText(aliases)=="my aliases","settings preserved on upgrade");
            var tile=Directory.GetFiles(tiles,"*.png")[0];File.WriteAllText(tile,"previous");
            File.WriteAllText(sheet,"old sheet");File.WriteAllText(script,"old companion");
            bool failed=false;
            using(var held=new FileStream(asi,FileMode.Open,FileAccess.Read,FileShare.None)){
                try{Setup.Apply(root,false,n=>{});}catch(IOException){failed=true;}
            }
            Assert(failed&&File.ReadAllText(tile)=="previous"&&Directory.Exists(backups),"rollback");
            Assert(File.ReadAllText(sheet)=="old sheet"&&File.ReadAllText(script)=="old companion","consistent rollback");
            Setup.Apply(root,false,n=>{});
            Assert(new FileInfo(tile).Length>10000,"repaired");
            Assert(Directory.GetFiles(backups,Path.GetFileName(tile),SearchOption.AllDirectories).Any(f=>File.ReadAllText(f)=="previous"),"backup");
            File.WriteAllText(tile,"custom");
            Setup.Apply(root,true,n=>{});
            Assert(!File.Exists(asi)&&!File.Exists(script)&&Directory.GetFiles(tiles).Length==1,"uninstalled");
            Assert(!File.Exists(sheet)&&!File.Exists(Path.Combine(root,"plugins/GarageLens/Standouts.html")),"gallery removed");
            Assert(File.ReadAllText(tile)=="custom"&&File.ReadAllText(ini)=="my settings"&&File.ReadAllText(aliases)=="my aliases"&&File.ReadAllText(unrelated)=="sample","preserved");
            Console.WriteLine("PASS {0} checks, {1} layouts",count,i);return 0;
        }catch(Exception ex){Console.Error.WriteLine(ex);return 1;}
    }
}
