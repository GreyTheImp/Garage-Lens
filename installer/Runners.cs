using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;
using Json=System.Collections.Generic.Dictionary<string,object>;

internal static partial class Setup {
    // VISE Windows runner families + standalone engines used by community ports.
    // PortRadar display names can refer to front ends, plugins or entire packages.
    const RegexOptions NameOptions=RegexOptions.IgnoreCase|RegexOptions.CultureInvariant;
    static readonly Regex Runner=new Regex(@"^(?:(?:larp|cnf-larp|vodka|gimzzy|gimmzy|scarlett|thanos|kittygasm|dilih|jaxe|sousa|mini(?:xs|vi)|darner|(?:re|n)?victory|oceandrive|vesper|flint-vi|pengvin|aura)[\w. -]*|"+
        @"cnf|foxhound|nerr|harp|darp-core|kestrel(?:-next)?|vibox|ghostx(?:-engine)?|viking(?:-engine)?|legend(?:-fac)?|vice(?:-tay)?|xmem(?:-win)?|ditto|"+
        @"clancy|ctavi|darlinglucia|fatality|justcity|kovak|leila|leonida|palmline|ravana|revive-runtime|sixmoon|vivid|xcl|whiskey|"+
        @"somerandomgame|delusionfix|wieszjak|yotikz|leonidalarpcity|vikit|vcrr|project[ -]?h4nn4h|jhx|j-?box|sas[ -]?larp|rodrion[ -]?vi|operation-native-larp|ryuki|cnf-inevitable|"+
        @"(?:tequila|cointosser|lmb|fidelity-hustler|vibox|yotikz|vcrr|dagorhir|inevitable)(?:[_. -][\w. -]+)?|"+
        @"beer|shiraz-game|bloody-game|shi8-(?:game|engine)|shadder-v\d+-engine|doomsday|vicious|sunset|anachronic|off-record|"+
        @"jbox-native|winmac|gdk-run|sludgemu(?:-runtime|-cli)?|kxr\d+-n\d+)\.exe\z",NameOptions);
    static readonly Regex Ignore=new Regex(@"launcher|setup|install|stock|unins|updat|crash|reporter|helper|config|server|"+
        @"^(?:game_|gta|kelvaroq|coroq|vc_redist|build-script-|shadermaker|packtool|tequila-native|darner-native|larp-(?:convert|baker|shader-baker|pack))|"+
        @"^(?:larp-vega|larp-switch|nerr|visix|bloody|bloody-builder|shi8|shi8-native|hustleramd|vodka-native|jbox-native-make|shiraz-native(?:-start)?|probe|make-pack)\.exe\z|"+
        @"^(?:LarpSandwich|larp-frontier|larpgpufixer|dilih-stable|gim[mz]zylarp|golden[ -]?hour|darp|bandaid|KXR|Delusion|QuicksilverVI|"+
        @"ignition|xsemu|revive|dxc|cargo|rustc|cnf-mods|GarageLensCheck|Get_Images)\.exe\z",NameOptions);
    static readonly string[] Layouts={"","bin","bin/OptiScalerRuntime","engine","runtime","runtime/bin","larp/bin","vodka/bin",
        "minixs/bin","dilih/bin","jaxe/bin","sousa/bin","vesper","larp","vodka","LarpSandwich/bin","aura/engine",
        "build/bin","build/ninja-release/bin","dist/bin","release","fast","diag","dist","runner","runner/bin","x64/Release",
        "app","app/bin","game","game/bin","translator","translator/bin",
        "native","native/bin","bin/native","engine/native","runtime/native","runtime/bin/native","VisixHustler/native",
        "amd","LARPSLOP","build/diag","build/release","build/tracy","Vega/Stable","Vega/Stable/bin","nomesh","nomesh/bin",
        "files/bin","data/program","program"};
    static readonly string[] Targets={"target","runtime/target","translator/target","src/target"};
    static readonly string[] Profiles={"release","diag","debug","fast","dist"};
    static readonly string[] Containers={"sources","runners","ports","builds","versions","launcher/versions"};
    static readonly string[] Launchers={"AmericasLauncher","Ignition","VIctoryBogdy","XSEmu","VILauncher","ViceLauncher",
        "LarpLauncher","Larp-Launcher","MiniXSLauncher","MiniVI Launcher","MiniXS Launcher","MiniVILauncher","MiniXS-Launcher","MiniVI-Launcher",
        "app.skuza.vodka","app.tequila.launcher","Programs/app.darner.launcher","Programs/KXR","viking","Bloody","warp-hustler"};
    static readonly Regex SkipFolder=new Regex(@"^\.|backup|rollback|^(_?cache|logs|plugins|profiles|scripts|mods|saves|shaders|node_modules)$",NameOptions);

    static bool RawGame(string dir){
        return File.Exists(Path.Combine(dir,"game_scarlett_master.exe"))||Directory.EnumerateFiles(dir,"*.rpf").Any();
    }
    // A Windows filename in a Wine package may be an ARM64EC or x86 build.
    // Only an AMD64 PE can host the ASI and the Windows VISE bundle.
    static bool WindowsX64(string file){
        try{
            using(var input=new BinaryReader(File.Open(file,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete))){
                if(input.ReadUInt16()!=0x5A4D)return false;
                input.BaseStream.Position=0x3C;
                uint offset=input.ReadUInt32();
                if(offset<64||offset>input.BaseStream.Length-6)return false;
                input.BaseStream.Position=offset;
                return input.ReadUInt32()==0x4550&&input.ReadUInt16()==0x8664;
            }
        }catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
    }
    static bool Marked(string root){
        var dir=new DirectoryInfo(root);
        var parent=dir.Name.Equals("bin",StringComparison.OrdinalIgnoreCase)?dir.Parent:null;
        // A complete host also identifies a renamed engine. Check() validates its
        // manifest, profile, Luau, and overlay before any mod files are written.
        if(File.Exists(Path.Combine(root,"vise_core.dll"))&&File.Exists(Path.Combine(root,"vise-bundle.json"))&&
           File.Exists(Path.Combine(root,"plugins/vise-luau.asi")))return true;
        bool shaders=Directory.Exists(Path.Combine(root,"shader-replace"))||File.Exists(Path.Combine(root,"shader_tune_table.json"));
        bool sdl=File.Exists(Path.Combine(root,"SDL3.dll"));
        if(sdl&&shaders)return true;
        foreach(string filename in new[]{"larp.toml","victory.toml","pengvin.toml","vibox.toml",".larp-root","config.toml"}){
            if(!File.Exists(Path.Combine(root,filename))&&(parent==null||!File.Exists(Path.Combine(parent.FullName,filename))))continue;
            if(shaders||sdl||(filename!="config.toml"&&parent!=null))return true;
        }
        return false;
    }
    static string[] Candidates(string root){
        if(!Directory.Exists(root))return new string[0];
        var dir=new DirectoryInfo(root);
        if(RawGame(root)||(dir.Name.Equals("bin",StringComparison.OrdinalIgnoreCase)&&dir.Parent!=null&&RawGame(dir.Parent.FullName)))
            return new string[0];
        var files=Directory.EnumerateFiles(root,"*.exe").Select(Path.GetFileName)
            .Where(n=>n.EndsWith(".exe",StringComparison.OrdinalIgnoreCase)&&!Ignore.IsMatch(n)&&WindowsX64(Path.Combine(root,n)))
            .OrderBy(n=>n.Length).ThenBy(n=>n,StringComparer.OrdinalIgnoreCase).ToArray();
        // Some GUIs have the same name as the child they start. The AMD
        // add-on's bin\hustler.exe is a converter, amd\hustler.exe is its host.
        files=files.Where(n=>!(Regex.IsMatch(n,@"^(?:yotikz|vibox|larpslop|anachronic)\.exe$",NameOptions)&&
            (File.Exists(Path.Combine(root,"bin",n))||File.Exists(Path.Combine(root,"bin/larp.exe"))||
             File.Exists(Path.Combine(root,"larp.exe"))))).ToArray();
        var known=files.Where(n=>Runner.IsMatch(n)||
            (dir.Name.Equals("amd",StringComparison.OrdinalIgnoreCase)&&n.Equals("hustler.exe",StringComparison.OrdinalIgnoreCase))).ToArray();
        if(known.Length>1&&known.Any(n=>n.Equals("sludgemu-runtime.exe",StringComparison.OrdinalIgnoreCase)))
            return known.OrderByDescending(n=>n.Equals("sludgemu-runtime.exe",StringComparison.OrdinalIgnoreCase)).ToArray();
        if(known.Length>0)return known;
        // A generic port.exe or an unfamiliar name alone is insufficient.
        return files.Length==1&&Marked(root)?files:new string[0];
    }
    internal static string Executable(string root){return Candidates(root).FirstOrDefault();}
    internal static string BuildLabel(string root){
        var exe=Executable(root);
        var dir=new DirectoryInfo(root);
        bool native=dir.Name.Equals("native",StringComparison.OrdinalIgnoreCase);
        if(String.Equals(exe,"cnf.exe",StringComparison.OrdinalIgnoreCase))return "CNF  /  "+exe;
        if(exe!=null&&exe.StartsWith("tequila",StringComparison.OrdinalIgnoreCase))
            return (native?"Tequila Native":"Tequila Classic")+"  /  "+exe;
        if(native&&exe!=null)return "Native  /  "+exe;
        if(exe!=null&&Regex.IsMatch(exe,@"^kxr\d+-n\d+\.exe$",NameOptions))
            return (dir.Name.Equals("OptiScalerRuntime",StringComparison.OrdinalIgnoreCase)?"KXR · OptiScaler":"KXR")+"  /  "+exe;
        if(dir.Name.Equals("bin",StringComparison.OrdinalIgnoreCase)&&dir.Parent!=null&&
           File.Exists(Path.Combine(dir.Parent.FullName,"LarpSandwich.exe"))){
            string file=Path.Combine(dir.Parent.FullName,"BUILD.txt");
            var line=File.Exists(file)?File.ReadLines(file).FirstOrDefault():"";
            var match=Regex.Match(line??"",@"^LarpSandwich v[\d.]+(?:-[\w.]+)?");
            return (match.Success?match.Value:"LarpSandwich")+"  /  "+exe;
        }
        return exe;
    }

    // Enumerate package levels only, skipping junctions and backup folders.
    static bool PlainDirectory(string path){
        try{return Directory.Exists(path)&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)==0;}
        catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
    }
    static bool PlainSubfolder(string root,string sub){
        foreach(string part in sub.Split('/')){
            root=Path.Combine(root,part);
            if(!PlainDirectory(root))return false;
        }
        return true;
    }
    static IEnumerable<string> Children(string dir){
        try{
            if(PlainDirectory(dir))return Directory.EnumerateDirectories(dir)
                .Where(p=>!SkipFolder.IsMatch(Path.GetFileName(p))&&PlainDirectory(p)).Take(256).ToArray();
        }catch(IOException){}catch(UnauthorizedAccessException){}
        return new string[0];
    }
    static IEnumerable<string> Locations(string package){
        foreach(var sub in Layouts)if(PlainSubfolder(package,sub))yield return Path.Combine(package,sub);
        foreach(string target in Targets){
            string dir=Path.Combine(package,target);
            if(!PlainSubfolder(package,target))continue;
            foreach(string arch in new[]{"","x86_64-pc-windows-msvc","x86_64-pc-windows-gnu"}){
                string build=Path.Combine(dir,arch);
                if(PlainDirectory(build))foreach(string profile in Profiles)
                    if(PlainDirectory(Path.Combine(build,profile)))yield return Path.Combine(build,profile);
            }
        }
    }
    static IEnumerable<string> Packages(string dir){
        yield return dir;
        foreach(var name in Containers.Where(n=>PlainSubfolder(dir,n)))
            foreach(var package in Children(Path.Combine(dir,name)))yield return package;
        string leaf=Path.GetFileName(dir);
        if(leaf.Equals("VILauncher",StringComparison.OrdinalIgnoreCase))
            foreach(var package in Children(Path.Combine(dir,"target")))yield return package;
    }
    internal static List<string> Find(string path,bool children){
        var result=new List<string>();
        if(String.IsNullOrWhiteSpace(path))return result;
        path=Path.GetFullPath(path.Trim().Trim('"'));
        if(File.Exists(path))path=Path.GetDirectoryName(path);
        if(!PlainDirectory(path))return result;
        var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var roots=new[]{path}.AsEnumerable();
        if(children)roots=roots.Concat(Children(path));
        foreach(var root in roots)foreach(var package in Packages(root)){
            foreach(string candidate in Locations(package)){
                try{
                    string dir=Path.GetFullPath(candidate).TrimEnd('\\');
                    if(dir.Length>2&&seen.Add(dir)&&Executable(dir)!=null)result.Add(dir);
                }catch(IOException){}catch(UnauthorizedAccessException){}
            }
        }
        return result;
    }

    // Read launcher preferences only from their known AppData locations.
    // Ignore invalid, remote and relative paths, including drive-relative paths.
    static string LocalPath(string value){
        if(String.IsNullOrWhiteSpace(value)||!Regex.IsMatch(value,@"^[A-Za-z]:[\\/]"))return null;
        try{
            string path=Path.GetFullPath(value);
            return new DriveInfo(Path.GetPathRoot(path)).DriveType==DriveType.Fixed?path:null;
        }catch(ArgumentException){}catch(IOException){}catch(UnauthorizedAccessException){}catch(NotSupportedException){}
        return null;
    }
    static string Preference(string root,string file,string key){
        try{
            if(!File.Exists(Path.Combine(root,file)))return null;
            var data=Parse(ReadLocal(root,file));
            if(key=="larpExe"||key=="darnerExe"){
                object paths;
                if(!data.TryGetValue("paths",out paths)||(data=paths as Json)==null)return null;
            }
            return LocalPath(Field(data,key));
        }catch(InvalidDataException){}catch(IOException){}catch(UnauthorizedAccessException){}
        return null;
    }
    internal static IEnumerable<string> LauncherLocations(string appData){
        if(String.IsNullOrWhiteSpace(appData))yield break;
        foreach(string launcher in Launchers)yield return Path.Combine(appData,launcher);
        foreach(string dir in new[]{appData,Path.Combine(appData,"Programs")})
            foreach(var child in Children(dir)){
                var name=Path.GetFileName(child);
                if(Runner.IsMatch(name+".exe")||Launchers.Contains(name,StringComparer.OrdinalIgnoreCase))yield return child;
            }
        var custom=Preference(appData,"AmericasLauncher/config.json","CustomRunnersDir");
        if(custom!=null)yield return Path.Combine(custom,"sources");
        custom=Preference(appData,"VILauncher/settings.json","install_dir");
        if(custom!=null)yield return Path.Combine(custom,"target");
        custom=Preference(appData,"ViceLauncher/settings.json","WorkspaceRoot");
        if(custom!=null)yield return custom;
        foreach(var folder in new[]{"app.skuza.vodka","app.tequila.launcher","app.darner.launcher","Programs/app.darner.launcher"}){
            var exe=Preference(appData,folder+"/launcher-config.json",folder.Contains("darner")?"darnerExe":"larpExe");
            if(exe!=null&&File.Exists(exe)&&Regex.IsMatch(Path.GetFileName(exe),@"^(?:vodka|tequila|darner).*\.exe\z",NameOptions))
                yield return Path.GetDirectoryName(exe);
        }
    }
    internal static List<string> Discover(){
        var dirs=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var folder in new[]{Environment.SpecialFolder.LocalApplicationData,Environment.SpecialFolder.ApplicationData})
            dirs.UnionWith(LauncherLocations(Environment.GetFolderPath(folder)));
        string xsemu=LocalPath(Environment.GetEnvironmentVariable("XSEMU_RUNNERS_DIR"));
        if(xsemu!=null)dirs.Add(xsemu);
        string warp=LocalPath(Environment.GetEnvironmentVariable("WARP_HOME"));
        if(warp!=null)dirs.Add(warp);
        foreach(var drive in DriveInfo.GetDrives().Where(d=>d.DriveType==DriveType.Fixed&&d.IsReady))
            dirs.Add(Path.Combine(drive.RootDirectory.FullName,"Games"));
        var found=Find(AppDomain.CurrentDomain.BaseDirectory,false);
        found.AddRange(Find(Environment.CurrentDirectory,false));
        foreach(var dir in dirs)found.AddRange(Find(dir,true));
        return found.Distinct(StringComparer.OrdinalIgnoreCase).OrderBy(p=>p).ToList();
    }
}
