using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using Json=System.Collections.Generic.Dictionary<string,object>;

internal static partial class Setup {
    const string ReleaseApi="https://api.github.com/repos/letilav0/VISE/releases/";
    const string Releases="https://github.com/letilav0/VISE/releases/download/";
    const int MaxZip=96*1024*1024, MaxJson=8*1024*1024;
    internal sealed class Release {
        internal string Number, Digest;
        internal int Size;
        internal Release Sdk;
        internal bool IsSdk;
        internal string Bundle {get{return (IsSdk?"VISE-Developer-SDK-":"VISE-Runner-Bundle-")+Number+"-windows-x64";}}
        internal string Url {get{return Releases+"v"+Number+"/"+Bundle+".zip";}}
    }
    static bool Stable(string number){
        System.Version v;
        return Regex.IsMatch(number??"","^[0-9]+[.][0-9]+[.][0-9]+\\z")&&System.Version.TryParse(number,out v);
    }
    static Json Parse(byte[] bytes){
        try{
            var json=new JavaScriptSerializer{MaxJsonLength=MaxJson,RecursionLimit=32};
            var result=json.DeserializeObject(new UTF8Encoding(false,true).GetString(bytes).TrimStart('\uFEFF')) as Json;
            if(result!=null)return result;
        }catch(ArgumentException){}catch(InvalidOperationException){}
        throw new InvalidDataException("Invalid VISE metadata.");
    }
    static string Field(Json data,string key){
        object value;
        return data.TryGetValue(key,out value)?value as string:null;
    }
    static object[] Items(Json data,string key){
        object value;
        if(data.TryGetValue(key,out value)&&value is object[])return (object[])value;
        throw new InvalidDataException("Missing VISE list: "+key);
    }
    internal static Release ParseRelease(byte[] bytes){
        var data=Parse(bytes);
        string tag=Field(data,"tag_name")??"";
        if(!data.ContainsKey("draft")||!data.ContainsKey("prerelease")||
           !Object.Equals(data["draft"],false)||!Object.Equals(data["prerelease"],false)||
           !tag.StartsWith("v",StringComparison.Ordinal)||!Stable(tag.Substring(1)))
            throw new InvalidDataException("Expected a stable VISE release.");
        var release=new Release{Number=tag.Substring(1)};
        ReadAsset(data,release);
        var sdk=new Release{Number=release.Number,IsSdk=true};
        if(ReadAsset(data,sdk))release.Sdk=sdk;
        return release;
    }
    static bool ReadAsset(Json data,Release release){
        var matches=Items(data,"assets").OfType<Json>().Where(a=>Field(a,"name")==release.Bundle+".zip").ToArray();
        if(matches.Length==0&&release.IsSdk)return false;
        if(matches.Length!=1)throw new InvalidDataException("Missing or ambiguous VISE release asset.");
        var file=matches[0];
        var digest=Field(file,"digest")??"";
        if(Field(file,"browser_download_url")!=release.Url||Field(file,"state")!="uploaded"||
           !Regex.IsMatch(digest,@"^sha256:[a-fA-F0-9]{64}\z")||!file.ContainsKey("size")||!(file["size"] is int)||
           (int)file["size"]<=0||(int)file["size"]>MaxZip)
            throw new InvalidDataException("Cannot verify the official Windows bundle.");
        release.Size=(int)file["size"];
        release.Digest=digest.Substring(7).ToUpperInvariant();
        return true;
    }
    // Only offer the offline-tested fallback on a compatibility failure. Never
    // retry an integrity failure with a different archive or downgrade a host.
    internal sealed class UnsupportedHost:IOException {
        internal UnsupportedHost(string message):base(message){}
    }
    internal static readonly Release Baseline=new Release{Number="1.2.6",Size=20890570,
        Digest="C375EF5C80E5476807806F024A486E712086D36AF450512FFC001B3A68D5CA62"};
    internal static bool OfferBaseline(string current,string target){
        var baseline=new System.Version(Baseline.Number);
        return new System.Version(target)>baseline&&(current==""||new System.Version(current)<baseline);
    }
    static string Fields(string header,string type){
        var match=Regex.Match(header,@"(?s)typedef struct "+type+@"\s*\{(.*?)\}\s*"+type+";");
        if(!match.Success)throw new UnsupportedHost("Missing VISE SDK declaration: "+type);
        return Regex.Replace(match.Groups[1].Value,@"(?s)/\*.*?\*/|\s+","");
    }
    internal static void CheckHeader(string header){
        if(!Regex.IsMatch(header,@"(?m)^[ \t]*#define\s+VISE_ABI_MAJOR\s+1\b"))
            throw new UnsupportedHost("Unsupported VISE SDK ABI major version.");
        string reference;
        using(var reader=new StreamReader(Resource("vise.h")))reference=reader.ReadToEnd();
        foreach(var type in new[]{"vise_host_api_v1","vise_draw_api_v1"}){
            if(!Fields(header,type).StartsWith(Fields(reference,type),StringComparison.Ordinal))
                throw new UnsupportedHost("VISE changed its native interface: "+type);
        }
    }
    internal static void VerifySdk(Release release,bool force=false){
        if(!force&&release.Number==Baseline.Number&&release.Digest==Baseline.Digest)return;
        if(release.Sdk==null)throw new UnsupportedHost("No matching VISE SDK is available.");
        var bytes=Fetch(release.Sdk,null);
        if(bytes.Length!=release.Sdk.Size||Fingerprint(bytes)!=release.Sdk.Digest)
            throw new InvalidDataException("VISE SDK verification failed.");
        using(var zip=new ZipArchive(new MemoryStream(bytes),ZipArchiveMode.Read)){
            var headers=zip.Entries.Where(e=>e.FullName.EndsWith("/include/vise.h",StringComparison.Ordinal)).ToArray();
            if(headers.Length!=1||headers[0].Length>1024*1024)throw new UnsupportedHost("Missing or ambiguous VISE SDK header.");
            using(var reader=new StreamReader(headers[0].Open()))CheckHeader(reader.ReadToEnd());
        }
    }
    static byte[] Download(string url,int limit,Action<int> progress){
        ServicePointManager.SecurityProtocol|=SecurityProtocolType.Tls12;
        var req=(HttpWebRequest)WebRequest.Create(url);
        req.UserAgent="Garage-Lens-Setup/"+Version;req.Timeout=30000;req.ReadWriteTimeout=30000;
        using(var response=(HttpWebResponse)req.GetResponse())
        using(var input=response.GetResponseStream())
        using(var output=new MemoryStream()){
            var host=response.ResponseUri.Host;
            if(response.ResponseUri.Scheme!="https"||response.StatusCode!=HttpStatusCode.OK||
               !(host=="api.github.com"||host=="github.com"||host.EndsWith(".githubusercontent.com",StringComparison.OrdinalIgnoreCase))||
               response.ContentLength>limit)throw new IOException("Unexpected GitHub response.");
            byte[] buffer=new byte[65536];int n,last=-1;
            while((n=input.Read(buffer,0,buffer.Length))>0){
                if(output.Length+n>limit)throw new InvalidDataException("VISE download exceeds expected size.");
                output.Write(buffer,0,n);
                int done=(int)(output.Length*100/limit);
                if(progress!=null&&done!=last){progress(done);last=done;}
            }
            return output.ToArray();
        }
    }
    internal static Release Lookup(string number=null){
        if(number!=null&&!Stable(number))throw new InvalidDataException("Invalid VISE version.");
        var release=ParseRelease(Download(ReleaseApi+(number==null?"latest":"tags/v"+number),MaxJson,null));
        if(number!=null&&number!=release.Number)throw new InvalidDataException("Unexpected VISE release.");
        return release;
    }
    internal static byte[] Fetch(Release release,Action<int> progress){
        return Download(release.Url,release.Size,progress);
    }
    static byte[] ReadLocal(string root,string key){
        var path=Safe(root,key);
        if(new FileInfo(path).Length>MaxJson)throw new InvalidDataException("Oversized VISE metadata: "+key);
        return File.ReadAllBytes(path);
    }
    static readonly string[][] RequiredNatives={
        new[]{"UIEVENTS::EVENTS_UI_PEEK_MESSAGE","0x0D8086C86FDC8EFC","0x044CCBA0"},
        new[]{"UIEVENTS::_EVENTS_UI_NOTIFY_ARRAY_ADDED_AT","0x8B6E7A69382F1CE0","0x044CC680"},
        new[]{"VEHICLE::GET_MAKE_NAME_FROM_VEHICLE_MODEL","0x0ED48AFE8A2DE9E3","0x04A83FD0"},
        new[]{"VEHICLE::_GET_VEHICLE_MAKE_TEXT_FROM_MODEL","0x9226881282A84EA0","0x04A86960"},
        new[]{"VEHICLE::_GET_VEHICLE_MODEL_FROM_ITEM","0x745232A5EAF4CDBF","0x04A86CA0"}
    };
    // These three official Windows releases predate vise-bundle.json.
    static string LegacyVersion(string hash){
        switch(hash){
            case "AF969309F885302AA05AF632AC117D752AD640907B2BE73EB238C3371740A1A9":return "0.2.0";
            case "9FA1E6C8DD55A2F04B28A7A4E2DA70DB15C0B7021D91159287E7AEB604F888CA":return "0.2.1";
            case "7BE26B5B931D1812057A5A4F6088252F9EF7E292267EFA49BA7231A6A9A1026C":return "0.3.0";
            default:return "";
        }
    }
    static string CheckMetadata(Func<string,byte[]> read,bool manifest){
        string number="";
        if(manifest){
            var data=Parse(read("vise-bundle.json"));
            number=Field(data,"version");
            if(!Stable(number)||
               Field(data,"schema")!="vise.bundle_manifest.v1"||Field(data,"target_build")!="1.0.2.1"||
               Field(data,"platform")!="windows-x64"||Field(data,"entry_proxy")!="xinput1_4.dll"||
               Field(data,"core_library")!="vise_core.dll"||!Regex.IsMatch(Field(data,"abi")??"",@"^1\.[0-9]+\z")||
               !Items(data,"bundled_plugins").Contains("plugins/vise-luau.asi"))
                throw new InvalidDataException("Unsupported VISE bundle. Requires Windows x64, ABI 1.x, Luau and game profile 1.0.2.1.");
        }
        var profile=Parse(read("profiles/1.0.2.1.json"));
        if(Field(profile,"build")!="1.0.2.1"||!profile.ContainsKey("pe_image_size")||!Object.Equals(profile["pe_image_size"],184995840)||
           !String.Equals(Field(profile,"coff_timestamp"),"0x6AF783D4",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Unsupported VISE game profile. Garage Lens requires 1.0.2.1.");
        var map=Parse(read("profiles/natives.1.0.2.1.json"));
        if(Field(map,"build")!="1.0.2.1")throw new InvalidDataException("Unexpected VISE native map.");
        var entries=Items(map,"natives").OfType<Json>().ToLookup(e=>Field(e,"name"));
        foreach(var spec in RequiredNatives){
            var found=entries[spec[0]].ToArray();
            if(found.Length!=1||!String.Equals(Field(found[0],"hash"),spec[1],StringComparison.OrdinalIgnoreCase)||
               !String.Equals(Field(found[0],"rva"),spec[2],StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("VISE native changed or missing: "+spec[0]);
        }
        return number;
    }
}
