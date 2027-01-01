using System;
using System.IO;
using System.IO.Compression;

using System.Linq;
using System.Collections.Generic;
using System.Diagnostics;
using System.Reflection;

using System.Text.RegularExpressions;
using System.Security.Cryptography;

[assembly: AssemblyTitle("Garage Lens Setup")]
[assembly: AssemblyProduct("Garage Lens")]
[assembly: AssemblyVersion("0.6.2.0")]
[assembly: AssemblyFileVersion("0.6.2.0")]
[assembly: AssemblyInformationalVersion("0.6.2 beta")]

internal static partial class Setup {
    internal const string Version="0.6.2";
    internal const string ViseUrl="https://github.com/letilav0/VISE/releases/latest";
    internal const string MissingVise="VISE is incomplete or missing • ";
    internal const string UpgradeNeeded="Update VISE before installing Garage Lens. Version 0.5.0 or later is required.";
    const string Asi="plugins/GarageLens.asi",Dir="plugins/GarageLens/",Script="scripts/GarageLens.luau";
    static bool Setting(string n){return n==Dir+"GarageLens.ini";}
    // Keep process detection on the runner. Ports that directly bootstrap
    // VISE can keep their profiles, scripts and plugins in a separate tree.
    internal static string ModRoot(string runner){
        var roots=new List<string>();
        if(File.Exists(Path.Combine(runner,"vise_core.dll")))roots.Add(runner);
        foreach(var sub in new[]{"vise","script-host"}){
            var dir=Safe(runner,sub);
            if(File.Exists(Path.Combine(dir,"vise_core.dll")))roots.Add(dir);
        }
        if(roots.Count>1)throw new IOException("Multiple VISE hosts here. Check the active root in vise.log and use the manual ZIP.");
        return roots.Count==1?roots[0]:runner;
    }
    static string Component(string root,string key){
        var variants=new[]{key,key.Replace("/","/.disabled/"),key+".off",key+".disabled"};
        var files=variants.Where(k=>File.Exists(Safe(root,k))).ToArray();
        if(files.Length>1)throw new IOException("Multiple copies of "+key+". Resolve them in your mod manager first.");
        return files.FirstOrDefault()??key;
    }
    internal static bool Disabled(string root){
        root=ModRoot(root);
        return Component(root,Asi)!=Asi||Component(root,Script)!=Script;
    }
    internal static bool Installed(string root){
        root=ModRoot(root);
        return File.Exists(Safe(root,Component(root,Asi)));
    }
    internal static string Check(string root,bool uninstall){
        string ignored;
        return Check(root,uninstall,out ignored);
    }
    internal static string Check(string root,bool uninstall,out string hostVersion){
        hostVersion="";
        string exe=Executable(root);
        if(exe==null)return "Choose the runner folder or its .exe file.";
        foreach(var file in Candidates(root).Select(n=>Path.Combine(root,n)))
           foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(file)))
             using(p){try{if(!String.Equals(p.MainModule.FileName,file,StringComparison.OrdinalIgnoreCase))continue;}catch{}
                return "Close the game and runner, then refresh.";}
        if(uninstall)return null;
        string runner=root;
        root=ModRoot(runner);
        bool integrated=root!=runner;
        if(!integrated&&Directory.Exists(Path.Combine(root,"vise"))&&!File.Exists(Path.Combine(root,"vise_core.dll")))
            return "Integrated VISE folder detected. Enable or repair it with your launcher.";
        var dir=new DirectoryInfo(root);
        if(!integrated&&dir.Name.Equals("native",StringComparison.OrdinalIgnoreCase)&&dir.Parent!=null&&
           exe.StartsWith("tequila",StringComparison.OrdinalIgnoreCase)&&!File.Exists(Path.Combine(root,"vise_core.dll"))&&
           File.Exists(Path.Combine(dir.Parent.FullName,"vise_core.dll")))
            return "Tequila Native shares the main VISE host. Select the parent Tequila folder.";
        foreach(string f in new[]{"vise_core.dll","xinput1_4.dll","vise.ini","plugins/vise-luau.asi","profiles/1.0.2.1.json","profiles/natives.1.0.2.1.json"}){
            if(integrated&&f=="xinput1_4.dll")continue;
            if(f=="plugins/vise-luau.asi"&&Component(root,f)!=f)
                return "VISE Luau is disabled. Enable vise-luau.asi in your mod manager, then refresh.";
            if(!File.Exists(Path.Combine(root,f))){
                if(integrated||Directory.Exists(Path.Combine(root,"script-host")))return "Integrated VISE is incomplete. Enable Luau and repair the host in your launcher.";
                return MissingVise+f;
            }
        }
        try{
            hostVersion=CheckMetadata(key=>ReadLocal(root,key),File.Exists(Path.Combine(root,"vise-bundle.json")));
            if(hostVersion=="")hostVersion=LegacyVersion(HashFile(Safe(root,"vise_core.dll")));
        }catch(InvalidDataException e){return e.Message;}
        bool inVise=true,overlay=true;
        foreach(string line in File.ReadLines(Path.Combine(root,"vise.ini"))){
            string value=line.Split(';','#')[0].Trim();
            if(value.StartsWith("["))inVise=Regex.IsMatch(value,@"(?i)^\[\s*vise\s*\]$");
            if(inVise&&Regex.IsMatch(value,@"(?i)^enable_overlay\s*="))
                overlay=Regex.IsMatch(value,@"(?i)^enable_overlay\s*=\s*(true|1)$");
            if(inVise&&Regex.IsMatch(value,@"(?i)^(plugins|scripts|profiles)_dir\s*=")&&
                !Regex.IsMatch(value,@"(?i)^(plugins|scripts|profiles)_dir\s*=\s*""?(?:\.[\\/])?\1[\\/]?""?$"))
                return "Custom VISE paths in vise.ini. Install the manual ZIP in the configured plugins and scripts folders.";
        }
        if(!overlay)
            return "Set enable_overlay = true in vise.ini, then refresh.";
        if(hostVersion!=""&&new System.Version(hostVersion)<new System.Version(0,5,0))return UpgradeNeeded;
        return null;
    }
    internal static Stream Resource(string name){return Assembly.GetExecutingAssembly().GetManifestResourceStream(name);}
    static string Hash(Stream stream){using(stream)using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","");}
    static string HashFile(string file){return Hash(File.OpenRead(file));}
    static string Safe(string root,string key){
        if(key.Contains("..")||key.Contains(":")||key.Contains("\\")||key.StartsWith("/")||key.Contains("//"))throw new InvalidDataException(key);
        string path=root;
        foreach(var part in key.Split('/')){
            path=Path.Combine(path,part);
            if((File.Exists(path)||Directory.Exists(path))&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Linked path blocked • "+path);
        }
        if(!Path.GetFullPath(path).StartsWith(root+"\\",StringComparison.OrdinalIgnoreCase))throw new IOException(key);
        return path;
    }
    internal static string Apply(string path,bool remove,Action<int> progress){
        var root=Path.GetFullPath(path).TrimEnd('\\');
        string err=Check(root,remove);if(err!=null)throw new IOException(err);
        bool disabled=Disabled(root);
        root=ModRoot(root);
        string asi=Component(root,Asi),script=Component(root,Script);
        using(var zip=new ZipArchive(Resource("GarageLens.zip"),ZipArchiveMode.Read)){
            var entries=zip.Entries.Where(e=>e.Name!="").OrderBy(e=>e.FullName==Asi?1:0).ToArray();
            var names=new HashSet<string>(entries.Select(e=>e.FullName),StringComparer.OrdinalIgnoreCase);
            if(entries.Length!=216||!names.Contains(Dir+"badges.png")||names.Count!=entries.Length||!names.Contains(Asi)||!names.Contains(Script)||
               !names.Contains(Dir+"GarageLens.ini")||!names.Contains(Dir+"NOTICE.txt")||!names.Contains(Dir+"studio.png")||!names.Contains(Dir+"Standouts.html")||
               names.Count(n=>n.StartsWith(Dir+"portraits/",StringComparison.Ordinal)&&n.EndsWith(".png",StringComparison.Ordinal))!=194||
               !Enumerable.Range(0,15).All(i=>names.Contains(Dir+"standouts/atlas"+i.ToString("00")+".png")))
                throw new InvalidDataException("Payload");
            string stamp=DateTime.UtcNow.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N").Substring(0,8);
            string backup=Safe(root,"GarageLens-Backups/"+stamp);
            var undo=new Stack<Action>();int changed=0,kept=0,backed=0,number=0;
            try{
                foreach(var entry in entries){
                    string key=entry.FullName;
                    if(key!=Asi&&key!=Script&&!key.StartsWith(Dir,StringComparison.Ordinal))throw new InvalidDataException(key);
                    if(key==Asi)key=asi;
                    if(key==Script)key=script;
                    string dst=Safe(root,key),old=Path.Combine(backup,key);
                    bool exists=File.Exists(dst);
                    progress(++number*100/entries.Length);
                    if(Setting(key)&&(exists||remove)){kept++;continue;}
                    string expected=Hash(entry.Open());
                    bool same=exists&&expected==HashFile(dst);
                    if(remove?!same:same){if(remove&&exists)kept++;continue;}
                    if(exists){
                        Directory.CreateDirectory(Path.GetDirectoryName(old));
                        File.Copy(dst,old,false);
                        if(HashFile(dst)!=HashFile(old))throw new IOException(key);
                        backed++;
                    }
                    if(remove){
                        File.Delete(dst);
                    }else{
                        Directory.CreateDirectory(Path.GetDirectoryName(dst));
                        string temp=dst+"."+stamp+".part";
                        try{
                            using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write))
                            using(var input=entry.Open())input.CopyTo(output);
                            if(HashFile(temp)!=expected)throw new InvalidDataException(key);
                            if(exists)File.Replace(temp,dst,null);else File.Move(temp,dst);
                        }finally{if(File.Exists(temp))File.Delete(temp);}
                    }
                    undo.Push(()=>{if(exists)File.Copy(old,dst,true);else if(File.Exists(dst)&&HashFile(dst)==expected)File.Delete(dst);});
                    changed++;
                }
            }catch(Exception ex){
                bool restored=true;
                while(undo.Count>0)try{undo.Pop()();}catch{restored=false;}
                throw new IOException(ex.Message+"  "+(restored?"Changes reverted.":"Manual recovery • "+backup),ex);
            }
            return (remove?"Files removed":disabled?"Updated while disabled. Enable the ASI and Luau in your mod manager.":"Installation verified")+" • "+changed+
                (backed>0?"   Backup • "+"GarageLens-Backups\\"+stamp:"")+
                (remove&&kept>1?"   Modified files kept.":"");
        }
    }
}
