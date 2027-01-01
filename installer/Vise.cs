using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;
using Json=System.Collections.Generic.Dictionary<string,object>;

internal static partial class Setup {
    const string Tracker=".vise-install-manifest.json";
    // Only these files may be written from an archive. The proxy goes last.
    static readonly string[] Parts={
        "licenses/VISE.txt","licenses/Luau.txt","profiles/1.0.2.1.json","profiles/natives.1.0.2.1.json",
        "vise.ini","vise-bundle.json","plugins/vise-luau.asi","vise_core.dll","xinput1_4.dll"
    };
    static readonly string[] Extras={
        "ViceHook.dll","plugins/vise-menu.asi","plugins/vise-mnk.asi","plugins/vise-vfs.asi",
        "plugins/vise-textures.asi","plugins/vise-console.asi","plugins/.disabled/vise-console.asi",
        "plugins/vise_table_merge.dll"
    };
    internal static string ViseBlock(string root){
        var problem=Check(root,true);
        if(problem!=null)return problem;
        if(Integrated(root))return "Integrated host detected. Do not install a second VISE.";
        foreach(var key in new[]{"dinput8.dll","xinput1_4.dll.off",Tracker,".vise-manage-manifest.json","version.dll","dsound.dll","dxgi.dll"}.Concat(Parts).Concat(Extras)){
            string path=Safe(root,key);
            if(File.Exists(path)||Directory.Exists(path))return "Existing file • "+key+". Check the VISE installer before proceeding.";
        }
        return null;
    }
    static bool Integrated(string root){
        if(Directory.Exists(Path.Combine(root,"script-host"))||Directory.Exists(Path.Combine(root,"vise")))return true;
        var dir=new DirectoryInfo(root);
        return dir.Name.Equals("native",StringComparison.OrdinalIgnoreCase)&&dir.Parent!=null&&
            File.Exists(Path.Combine(root,"tequila.exe"))&&!File.Exists(Path.Combine(root,"vise_core.dll"))&&
            File.Exists(Path.Combine(dir.Parent.FullName,"vise_core.dll"));
    }
    internal static bool CanUpgrade(string root,string number){
        return Stable(number)&&!Integrated(root)&&
            !File.Exists(Path.Combine(root,".vise-manage-manifest.json"))&&!File.Exists(Path.Combine(root,"xinput1_4.dll.off"));
    }
    internal static Dictionary<string,byte[]> Unpack(Release release,byte[] data,bool previous=false){
        if(data.Length!=release.Size||Hash(new MemoryStream(data))!=release.Digest)
            throw new InvalidDataException("VISE size or SHA-256 mismatch. Installation stopped.");
        var files=new Dictionary<string,byte[]>();
        using(var zip=new ZipArchive(new MemoryStream(data),ZipArchiveMode.Read)){
            foreach(var key in Parts.Concat(Extras)){
                string source=key=="plugins/vise-console.asi"?"plugins/.disabled/vise-console.asi":key;
                var entries=zip.Entries.Where(e=>e.FullName==release.Bundle+"/"+source).ToArray();
                if(previous&&key=="vise-bundle.json"&&entries.Length==0)continue;
                if(entries.Length==0&&Extras.Contains(key))continue;
                if(entries.Length!=1||entries[0].Length<=0||entries[0].Length>32*1024*1024)
                    throw new InvalidDataException("Unexpected bundle entry: "+source);
                using(var input=entries[0].Open()){
                    var bytes=new byte[(int)entries[0].Length];
                    int pos=0,n;
                    while(pos<bytes.Length&&(n=input.Read(bytes,pos,bytes.Length-pos))>0)pos+=n;
                    if(pos!=bytes.Length||input.ReadByte()!=-1)throw new InvalidDataException(source);
                    files.Add(key,bytes);
                }
            }
        }
        string found;
        try{found=CheckMetadata(k=>files[k],files.ContainsKey("vise-bundle.json"));}
        catch(InvalidDataException e){
            if(previous)throw;
            throw new UnsupportedHost(e.Message);
        }
        if(found==""&&previous)found=LegacyVersion(Fingerprint(files["vise_core.dll"]));
        if(found!=release.Number||(!previous&&new System.Version(found)<new System.Version(0,5,0)))
            throw new InvalidDataException("VISE version mismatch.");
        return files;
    }
    static string Fingerprint(byte[] bytes){return Hash(new MemoryStream(bytes));}

    // Keep the official Windows installer's ownership list in sync without
    // claiming personal files, settings, or optional plugins we did not install.
    static byte[] UpdateTracker(string root,Release release,Dictionary<string,byte[]> files,List<string> keys){
        var data=Parse(ReadLocal(root,Tracker));
        if(!data.ContainsKey("file_hashes"))data["file_hashes"]=new Json(); // Early 0.3 installers
        if(Field(data,"schema")!="vise.installer_manifest.v1"||!(data["file_hashes"] is Json))
            throw new InvalidDataException("Unknown VISE installer manifest. Use the VISE installer.");
        var hashes=(Json)data["file_hashes"];
        var tracked=Items(data,"installed_files").Cast<string>().ToList();
        foreach(var key in keys){
            if(!tracked.Contains(key,StringComparer.OrdinalIgnoreCase))tracked.Add(key);
            hashes[key]=Fingerprint(files[key]).ToLowerInvariant();
        }
        data["installed_files"]=tracked;
        data["bundle_name"]=release.Bundle;
        data["installed_at_utc"]=DateTime.UtcNow.ToString("o");
        return Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(data));
    }
    internal static void InstallVise(string path,Release release,byte[] data,string current,Action<int> progress){
        var files=Unpack(release,data);
        VerifySdk(release);
        Dictionary<string,byte[]> previous=null;
        if(current!=""){
            if(!Stable(current)||new System.Version(current)>=new System.Version(release.Number))
                throw new InvalidDataException("VISE is already up to date or newer.");
            // Verify ownership even for manual or earlier Garage Lens installs.
            var old=Lookup(current);
            previous=Unpack(old,Fetch(old,n=>progress(50+n/4)),true);
        }
        ApplyVise(path,release,files,current,previous,progress);
    }
    internal static void ApplyVise(string path,Release release,Dictionary<string,byte[]> files,string current,
                                  Dictionary<string,byte[]> previous,Action<int> progress){
        string root=Path.GetFullPath(path).TrimEnd('\\');
        if(root.Length<=2)throw new IOException(path);
        bool update=current!="";
        var keys=Parts.ToList();
        if(!update){
            var blocker=ViseBlock(root);if(blocker!=null)throw new IOException(blocker);
        }else{
            string detected;
            var problem=Check(root,false,out detected);
            if((problem!=null&&problem!=UpgradeNeeded)||detected!=current||!CanUpgrade(root,detected)||previous==null)
                throw new IOException(problem??"VISE installation changed or managed by another loader. Refresh and try again.");
            keys.Remove("vise.ini");
            keys.InsertRange(0,Extras.Where(k=>File.Exists(Safe(root,k))));
            foreach(var key in keys)if(!files.ContainsKey(key))throw new IOException("Missing VISE component: "+key);
            if(File.Exists(Safe(root,Tracker))){
                files[Tracker]=UpdateTracker(root,release,files,keys);
                keys.Insert(keys.Count-1,Tracker);
            }
        }
        var before=new Dictionary<string,string>();
        foreach(var key in keys){
            string dst=Safe(root,key);
            if(!files.ContainsKey(key)||Directory.Exists(dst))throw new IOException("Incompatible VISE layout: "+key);
            if(!File.Exists(dst))continue;
            string hash=HashFile(dst);
            if(!update||(key!=Tracker&&(!previous.ContainsKey(key)||Fingerprint(previous[key])!=hash)))
                throw new IOException("Modified or unrecognized VISE file: "+key+". No files changed.");
            before.Add(key,hash);
        }
        string stamp="VISE-"+DateTime.UtcNow.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N").Substring(0,8);
        string backup=Safe(root,"GarageLens-Backups/"+stamp);
        var undo=new Stack<Action>();
        int count=0;
        try{
            foreach(var key in keys){
                string dst=Safe(root,key),old=Path.Combine(backup,key),expected=Fingerprint(files[key]);
                bool exists=before.ContainsKey(key);
                if(exists&&before[key]==expected)continue;
                Directory.CreateDirectory(Path.GetDirectoryName(dst));
                string temp=dst+"."+stamp+".part";
                try{
                    using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write))
                        output.Write(files[key],0,files[key].Length);
                    if(HashFile(temp)!=expected)throw new IOException(key);
                    if(exists){
                        Directory.CreateDirectory(Path.GetDirectoryName(old));
                        File.Copy(dst,old,false);
                        if(HashFile(old)!=before[key]||HashFile(dst)!=before[key])throw new IOException("File changed: "+key);
                        File.Replace(temp,dst,null);
                    }else File.Move(temp,dst);
                    undo.Push(()=>{
                        if(HashFile(dst)!=expected)throw new IOException(key);
                        if(exists)File.Copy(old,dst,true);else File.Delete(dst);
                    });
                    progress(75+(++count)*24/keys.Count);
                }finally{if(File.Exists(temp))File.Delete(temp);}
            }
            string actual;
            var failure=Check(root,false,out actual);
            if(failure!=null||actual!=release.Number)throw new IOException(failure??"VISE version mismatch.");
            progress(100);
        }catch(Exception ex){
            bool restored=true;
            while(undo.Count>0)try{undo.Pop()();}catch{restored=false;}
            throw new IOException(ex.Message+(restored?" Changes reverted.":" Manual recovery: "+backup),ex);
        }
    }
}
