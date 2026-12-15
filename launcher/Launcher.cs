using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;
using System.Drawing;
using System.Linq;
using System.Net;
using System.Text.RegularExpressions;
using System.Text;
using System.Diagnostics;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Web.Script.Serialization;

sealed class Launcher : Form {
    static Color C(string hex) {return ColorTranslator.FromHtml("#"+hex);}
    static readonly Color Navy=C("192F34"), PanelColor=C("27464B"), Pale=C("D1E5D7"), Mint=C("B5EF62"), Gold=C("FFDB70");
    static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
    readonly Button checkUpdates;
    static readonly string Local=Path.Combine(Root,".local");
    readonly string[] paths={"",""};
    readonly Label[] files=new Label[2];
    readonly Button[] browse=new Button[2];
    readonly ToolTip tips=new ToolTip();
    readonly Banner banner=new Banner();
    readonly ProgressBar progress=new ProgressBar();
    readonly TextBox output=new TextBox();
    readonly Panel detail=new Panel();
    readonly Button action, rebuild, logButton, folder, uninstall;
    readonly Label headline, note, state;
    Toolchain tools;
    bool busy,playing,modernSelection=true;
    string logFile=Path.Combine(Local,"launcher.log");
    StreamWriter writer;
    static string Q(string input){return "\""+input+"\"";}
    Label Write(Control parent,string text,int x,int y,int w,int h,float size,Color ink,bool bold=false){
        Label l=new Label {Text=text,Bounds=new Rectangle(x,y,w,h),Font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular),
          ForeColor=ink,BackColor=Color.Transparent,AutoEllipsis=true,TextAlign=ContentAlignment.MiddleLeft,UseMnemonic=false};
        parent.Controls.Add(l);return l;
    }
    Button Make(Control parent,string text,int x,int y,int w,int h,bool primary=false){
        Button b=new GardenButton(primary) {Text=text,Bounds=new Rectangle(x,y,w,h),Font=new Font("Segoe UI",primary?12:10,FontStyle.Bold),
          BackColor=primary?Mint:C("27465C"),ForeColor=primary?C("133702"):Color.White,Cursor=Cursors.Hand,FlatStyle=FlatStyle.Flat};
        b.FlatAppearance.BorderSize=0;b.FlatAppearance.MouseOverBackColor=primary?C("B2F9DC"):C("375C71");
        parent.Controls.Add(b);return b;
    }
    internal Launcher(){
        Text="Plants vs. Zombies 2   •   Windows Launcher";ClientSize=new Size(940,610);StartPosition=FormStartPosition.CenterScreen;
        LoadIcon();
        BackColor=Navy;DoubleBuffered=true;FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        Font=new Font("Segoe UI",10);AutoScaleMode=AutoScaleMode.None;AllowDrop=true;
        Controls.Add(banner);
        Write(this,"Your game files",34,202,302,34,15,Gold,true);
        state=Write(this,"Checking build tools…",340,202,370,34,10,Mint,true);
        state.TextAlign=ContentAlignment.MiddleRight;
        checkUpdates=Make(this,"Check for updates",725,202,179,35);
        checkUpdates.Click+=async delegate{await CheckUpdates();};
        Write(this,"Choose both files or drop them here. They stay on this computer.",35,236,868,26,10,Pale);
        for(int k=0;k<2;k++){
            int i=k;
            Panel row=new Panel {Bounds=new Rectangle(36,277+i*64,868,56),BackColor=PanelColor};
            Controls.Add(row);
            Write(row,i==0?"APK":"OBB",14,8,65,40,10,Gold,true);
            files[i]=Write(row,"",85,8,635,40,11,Color.White);
            browse[i]=Make(row,"Browse…",741,10,114,36);
            browse[i].Click+=delegate{
                string ext=i==0?"apk":"obb";
                using(var dialog=new OpenFileDialog{Title=i==0?"Select the North America APK (13.6.3 or 1.6.2)":"Select the matching main.1072 or main.7 OBB",
                     Filter="Game file (*."+ext+")|*."+ext,CheckFileExists=true,RestoreDirectory=true}){
                    if(dialog.ShowDialog(this)==DialogResult.OK)SelectFile(dialog.FileName);
                }
            };
        }
        headline=Write(this,"Checking local installation…",34,414,860,32,13,Color.White,true);
        note=Write(this,"",35,447,866,28,10,Pale);
        progress.SetBounds(36,486,868,6);Controls.Add(progress);
        logButton=Make(this,"Build log",36,523,118,50);logButton.Click+=delegate{ToggleLog();};
        folder=Make(this,"Game folder",164,523,145,50);
        folder.Click+=delegate{Process.Start("explorer.exe",Q(Path.GetDirectoryName(Game)));};
        rebuild=Make(this,"Rebuild",319,523,142,50);
        rebuild.Click+=async delegate{if(PlayInstalled)Play();else await Build();};
        uninstall=Make(this,"Uninstall",471,523,127,50);
        uninstall.Click+=async delegate{await UninstallGame();};
        action=Make(this,"Checking…",608,523,296,50,true);action.Enabled=false;
        action.Click+=async delegate{if(offers.ContainsKey(VersionId))await Build(true);else if(File.Exists(Game))Play();else await Build();};
        detail.Bounds=new Rectangle(36,201,868,203);detail.BackColor=PanelColor;Controls.Add(detail);
        output.SetBounds(12,10,844,183);output.Multiline=true;output.ReadOnly=true;output.ScrollBars=ScrollBars.Both;
        output.Font=new Font("Consolas",9);output.WordWrap=false;output.ForeColor=Mint;output.BackColor=PanelColor;output.BorderStyle=BorderStyle.None;
        detail.Controls.Add(output);detail.Visible=false;
        DragEnter+=delegate(object sender,DragEventArgs e){
            if(!busy && e.Data.GetDataPresent(DataFormats.FileDrop))e.Effect=DragDropEffects.Copy;
        };
        DragDrop+=delegate(object sender,DragEventArgs e){
            if(!busy)foreach(string path in (string[])e.Data.GetData(DataFormats.FileDrop))SelectFile(path);
        };
        FormClosing+=delegate(object sender,FormClosingEventArgs e){
            if(busy && !playing && e.CloseReason==CloseReason.UserClosing){
                e.Cancel=true;MessageBox.Show(this,"Setup is still running. You can minimize this window while it finishes.",Text);
            }
        };
        int height=Math.Min(288,Math.Max(152,Screen.PrimaryScreen.WorkingArea.Height-464));
        ClientSize=new Size(940,410+height);
        foreach(Control c in Controls)if(c!=banner)c.Top+=height-200;
        banner.Bounds=new Rectangle(0,0,940,height);
        Shown+=async delegate{
            try{
                LoadPaths();
                LoadIcon();banner.RefreshArt(GameRoot,IsModern());
                Task check=CheckUpdates();
                tools=await Task.Run(()=>Toolchain.Inspect());
                if(IsDisposed)return;
                RefreshHome();
                await check;
                if(IsDisposed)return;
                Log("Launcher ready. "+state.Text);
            }catch(Exception ex){Failure(ex);}
        };
        RefreshHome();
    }
    // Pin the release tag and asset before asking the player to update.
    const string Api="https://api.github.com/repos/DeadHaven-dev/PVZ2_WindowPort/";
    static string ReadGithub(string endpoint,string accept){
        var web=(HttpWebRequest)WebRequest.Create(Api+endpoint);
        web.Accept=accept;web.UserAgent="pvz2-windows-launcher";
        web.Timeout=6000;web.ReadWriteTimeout=6000;web.AllowAutoRedirect=false;
        web.CachePolicy=new System.Net.Cache.RequestCachePolicy(System.Net.Cache.RequestCacheLevel.NoCacheNoStore);
        using(var reply=web.GetResponse())using(var reader=new StreamReader(reply.GetResponseStream()))
            return reader.ReadToEnd().Trim();
    }
    static string BaseCommit(){
        string file=Path.Combine(Root,"REVISION");
        if(Directory.Exists(Path.Combine(Root,".git"))||File.Exists(Path.Combine(Root,".git"))){
            using(var p=Process.Start(new ProcessStartInfo("git.exe","rev-parse HEAD"){
                UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=Root,RedirectStandardOutput=true})){
                if(p.WaitForExit(3000)&&p.ExitCode==0)return p.StandardOutput.ReadToEnd().Trim();
            }
        }
        return File.Exists(file)?File.ReadAllText(file).Trim():"";
    }
    string Active(string version){
        string f=Path.Combine(Local,"active-"+version+".txt");
        if(!File.Exists(f))return null;
        try{
            string id=File.ReadAllText(f).Trim();
            if(Regex.IsMatch(id,@"\A[0-9a-f]{40}-[a-z0-9_]{6,24}\z") &&
               File.Exists(Path.Combine(Local,"versions",id,GamePath(version))))return id;
        }catch(IOException){}catch(UnauthorizedAccessException){}
        return null;
    }
    static string GamePath(string version){
        return Path.Combine(version=="13.6.3"?"build-13.6.3":"build",@"Release\pvz2-windows.exe");
    }
    string VersionId {get{return IsModern()?"13.6.3":"1.6.2";}}
    string GameRoot {get{string id=Active(VersionId);return id==null?Root:Path.Combine(Local,"versions",id);}}
    string Game {get{return Path.Combine(GameRoot,GamePath(VersionId));}}
    readonly Dictionary<string,Release> offers=new Dictionary<string,Release>();
    bool PlayInstalled {get{return offers.ContainsKey(VersionId)&&File.Exists(Game)&&(!paths.All(File.Exists)||tools==null);}}
    string updateStatus="Checking for updates…";
    bool checking;
    static bool Ahead(string from,string to){
        if(from==to)return false;
        if(!Regex.IsMatch(from,@"\A[0-9a-f]{40}\z"))throw new IOException("Missing local revision. Use the launcher bundle or a Git clone.");
        var json=ReadGithub("compare/"+from+"..."+to+"?per_page=1","application/vnd.github+json");
        var data=new JavaScriptSerializer{MaxJsonLength=16777216}.Deserialize<Dictionary<string,object>>(json);
        var status=(string)data["status"];
        if(status=="diverged")throw new IOException("Local and release histories have diverged.");
        return status=="ahead";
    }
    internal sealed class Asset {
        public long id {get;set;}
        public string name {get;set;}
        public string digest {get;set;}
        public long size {get;set;}
    }
    internal sealed class Release {
        public long id {get;set;}
        public string tag_name {get;set;}
        public string name {get;set;}
        public Asset[] assets {get;set;}
        public string sha;
        public Asset zip;
        public string Label {get{return String.IsNullOrWhiteSpace(name)?tag_name:name;}}
        public string Key {get{return id+"-"+(zip==null?"0-none":zip.id+"-"+zip.digest.Substring(7));}}
    }
    static Release Latest(){
        var release=new JavaScriptSerializer().Deserialize<Release>(ReadGithub("releases/latest","application/vnd.github+json"));
        if(release.id<=0||String.IsNullOrEmpty(release.tag_name))throw new IOException("Invalid GitHub release");
        release.sha=ReadGithub("commits/tags/"+Uri.EscapeDataString(release.tag_name),"application/vnd.github.sha");
        if(!Regex.IsMatch(release.sha,@"\A[0-9a-f]{40}\z"))throw new IOException("Invalid release revision");
        foreach(string filename in new[]{"pvz2-windows-source.zip","pvz2-windows-launcher.zip","PVZ2Launcher.zip"}){
            release.zip=release.assets.FirstOrDefault(a=>String.Equals(a.name,filename,StringComparison.OrdinalIgnoreCase));
            if(release.zip!=null)break;
        }
        var zip=release.zip;
        if(zip!=null&&(zip.id<=0||zip.size<=0||zip.size>2147483648L||!Regex.IsMatch(zip.digest??"",@"\Asha256:[0-9a-f]{64}\z")))
            throw new IOException("Invalid release ZIP size or checksum");
        return release;
    }
    async Task CheckUpdates(){
        if(checking||busy)return;
        checking=true;updateStatus="Checking for updates…";RefreshHome();
        try{
            var result=await Task.Run(()=>{
                ServicePointManager.SecurityProtocol|=SecurityProtocolType.Tls12;
                Release latest=Latest();
                string baseline=BaseCommit();
                var cache=new Dictionary<string,bool>();
                var pending=new Dictionary<string,Release>();
                foreach(string version in new[]{"13.6.3","1.6.2"}){
                    string id=Active(version);
                    string from=id==null?baseline:id.Substring(0,40);
                    string receipt=id==null?Path.Combine(Local,"release-"+version+".txt"):Path.Combine(Local,"versions",id,"RELEASE");
                    if(File.Exists(receipt)){
                        if(File.ReadAllText(receipt).Trim()!=latest.Key+"-"+latest.sha)pending[version]=latest;
                        continue;
                    }
                    if(!cache.ContainsKey(from))cache[from]=String.IsNullOrEmpty(from)||Ahead(from,latest.sha);
                    if(cache[from])pending[version]=latest;
                    else if(id==null&&from==latest.sha&&File.Exists(Path.Combine(Root,GamePath(version)))){
                        Directory.CreateDirectory(Local);
                        File.WriteAllText(receipt,latest.Key+"-"+latest.sha);
                    }
                }
                return pending;
            });
            if(IsDisposed)return;
            offers.Clear();foreach(var item in result)offers[item.Key]=item.Value;
            updateStatus="Up to date";
        }catch(Exception ex){
            if(IsDisposed)return;
            offers.Clear();updateStatus="Check unavailable";
            Log("GitHub update check failed. "+ex.Message);
        }finally{
            checking=false;if(!IsDisposed){RefreshHome();Log(state.Text);}
        }
    }
    void LoadIcon(){
        string path=Path.Combine(GameRoot,IsModern()?@"build-13.6.3\Release\content\pvz2.ico":@"build\assets\pvz2.ico");
        if(!File.Exists(path)){ShowIcon=false;return;}
        try{
            using(var stream=File.OpenRead(path))using(var icon=new Icon(stream,32,32)){
                Icon=(Icon)icon.Clone();ShowIcon=true;
            }
        }catch(ArgumentException){}catch(IOException){}
    }
    void ToggleLog(){
        detail.Visible=!detail.Visible;
        if(detail.Visible){detail.BringToFront();output.SelectionStart=output.Text.Length;output.ScrollToCaret();}
        logButton.Text=detail.Visible?"Game files":"Build log";
    }
    // These sizes only select the UI. build.py verifies both files by SHA-256.
    bool IsModern(){
        if(!paths.Any(File.Exists))return modernSelection;
        try{
            return (File.Exists(paths[0]) && new FileInfo(paths[0]).Length==67945626) ||
                   (File.Exists(paths[1]) && new FileInfo(paths[1]).Length==980946944);
        }catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
    }
    void LoadPaths(){
        var saved=new Dictionary<string,string>();
        var cache=Path.Combine(Local,"source.json");
        if(!File.Exists(cache) && File.Exists(Path.Combine(Local,"paths.json")))cache=Path.Combine(Local,"paths.json");
        modernSelection=Path.GetFileName(cache)=="source.json";
        Array.Clear(paths,0,paths.Length);
        if(File.Exists(cache)){
            try{saved=new JavaScriptSerializer().Deserialize<Dictionary<string,string>>(File.ReadAllText(cache))??saved;}
            catch(ArgumentException){Log("Saved paths could not be read. Select your files again.");}
        }
        string dir=Path.Combine(Root,"inputs");
        for(int i=0;i<2;i++){
            string ext=i==0?"apk":"obb";
            if(saved.ContainsKey(ext) && File.Exists(saved[ext]))paths[i]=saved[ext];
            else if(Directory.Exists(dir)){
                var names=Directory.GetFiles(dir,"*."+ext);
                if(names.Length==1)paths[i]=names[0];
            }
        }
    }
    void SelectFile(string file){
        string ext=Path.GetExtension(file).ToLowerInvariant();
        if((ext!=".apk" && ext!=".obb") || !File.Exists(file))return;
        paths[ext==".apk"?0:1]=file;
        if(detail.Visible)ToggleLog();
        RefreshHome();
    }
    void Status(string title,string msg,int percent){
        headline.Text=title;note.Text=msg;progress.Value=percent;tips.SetToolTip(note,msg);
    }
    void RefreshHome(){
        bool ready=File.Exists(Game), both=paths.All(File.Exists);
        for(int i=0;i<2;i++){
            files[i].Text=File.Exists(paths[i])?Path.GetFileName(paths[i]):i==0?"Select your Android application":"Select your matching expansion";
            tips.SetToolTip(files[i],paths[i]);browse[i].Enabled=!busy;
        }
        uninstall.Visible=ready;uninstall.Enabled=ready&&!checking&&!busy;
        rebuild.Visible=ready;rebuild.Enabled=!busy && tools!=null && both;folder.Visible=ready;
        action.Enabled=!busy && (ready || (tools!=null && both));
        checkUpdates.Enabled=!checking&&!busy;
        if(checking)action.Enabled=false;
        if(busy)return;
        bool pending=offers.ContainsKey(VersionId);
        string version=VersionId;
        bool missing=tools!=null && tools.Missing.Count>0;
        state.Text=version+"    •    "+(pending&&!checking?"Update available":updateStatus);
        state.ForeColor=pending||updateStatus=="Check unavailable"?Gold:Mint;
        bool fallback=PlayInstalled;
        rebuild.Enabled=ready&&!checking&&(fallback||(both&&tools!=null));
        rebuild.Text=fallback?"Play installed":"Rebuild";
        if(pending){
            action.Text="Update";
            action.Enabled=!checking&&tools!=null&&both;
            Status("Update available   •   "+offers[version].Label,
                both?"Get the latest game code from GitHub and rebuild with your local game files.":"Select the matching APK and OBB to update.",0);
        }else{
            action.Text=checking?"Checking…":ready?"Play":missing?"Set up && build":"Build game";
            if(ready)Status("Ready to play", "Windows   •   "+version+"    /    Built "+File.GetLastWriteTime(Game).ToString("MMM d, yyyy   h:mm tt"),100);
            else if(!both)Status("Waiting for your copy","Choose a matching North America pair. Use 13.6.3 with main.1072 or 1.6.2 with main.7.",0);
            else Status("Ready to build  •  "+version,"Setup verifies both files, prepares the tools and builds your Windows copy.",0);
        }
    }
    void Log(string message){
        if(String.IsNullOrWhiteSpace(message))return;
        if(output.TextLength>100000)output.Text=output.Text.Substring(50000);
        output.AppendText(message+Environment.NewLine);
        if(writer!=null)writer.WriteLine(message);
    }
    void Failure(Exception ex){
        busy=false;RefreshHome();Log(ex.Message);
        Status("Setup needs attention",ex.Message,0);
        if(!detail.Visible)ToggleLog();
    }
    static void RemoveGame(string exe){
        if(!File.Exists(exe))return;
        var dir=new DirectoryInfo(Path.GetDirectoryName(exe));
        for(var d=dir;d!=null&&!String.Equals(d.FullName,Root.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase);d=d.Parent)
            if((d.Attributes&FileAttributes.ReparsePoint)!=0)throw new IOException("Cannot uninstall through a linked folder.");
        var content=new DirectoryInfo(Path.Combine(dir.FullName,"content"));
        if(content.Exists&&(content.Attributes&FileAttributes.ReparsePoint)!=0)
            throw new IOException("Cannot uninstall linked game content.");
        File.Delete(exe);
        if(dir.Parent.Name!="build-13.6.3"||!content.Exists)return;
        string manifest=Path.Combine(content.FullName,"audio.tsv");
        File.Delete(Path.Combine(content.FullName,"art.pak"));
        if(File.Exists(manifest)){
            foreach(string line in File.ReadLines(manifest)){
                string name=line.Split('\t')[0];
                if(Regex.IsMatch(name,@"\A[A-Za-z0-9_-]+\z"))
                    File.Delete(Path.Combine(content.FullName,name+".wav"));
            }
            File.Delete(manifest);
        }
    }
    async Task UninstallGame(){
        if(busy||checking||!File.Exists(Game))return;
        string version=VersionId,active=Game,local=Path.Combine(Root,GamePath(version));
        if(MessageBox.Show(this,"Uninstall PvZ2 "+version+" from this launcher?\n\nThis removes the active game and its local base copy. Your profiles, APK, OBB, launcher and build cache stay on this PC.",
            "Uninstall game",MessageBoxButtons.YesNo,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
        busy=true;RefreshHome();Status("Uninstalling game","Keeping your profiles and original files.",0);
        try{
            await Task.Run(()=>{RemoveGame(local);if(active!=local)RemoveGame(active);});
            offers.Remove(version);
        }catch(Exception e){
            MessageBox.Show(this,"Close the game and try again.\n\n"+e.Message,"Uninstall incomplete",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }finally{busy=false;RefreshHome();}
    }
    void Play(){
        try{
            busy=true;playing=true;RefreshHome();action.Text="Starting…";
            if(IsModern()&&!File.Exists(Path.Combine(Path.GetDirectoryName(Game),@"content\art.pak")))
                throw new FileNotFoundException("Game content is missing. Choose Rebuild to restore the game.");
            using(var game=Process.Start(new ProcessStartInfo(Game){WorkingDirectory=Path.GetDirectoryName(Game),UseShellExecute=false})){
                if(game==null)throw new InvalidOperationException("Game failed to start.");
            }
            Close();
        }catch(Exception ex){playing=false;Failure(ex);}
    }
    void Line(string message){
        Log(message);
        string title=null;
        int percent=progress.Value;
        string m=message.Trim();
        if(m.StartsWith("Importing ")){title=m;percent=Math.Min(83,percent+4);}
        if(m.Contains("modern.cpp")){title="Compiling pvz2-windows.exe";percent=90;}
        if(m.StartsWith("Downloading source")){Status("Downloading update",m,3);return;}
        if(m.StartsWith("Verified ")){title="Verifying game files";percent=8;}
        if(m.StartsWith("Downloading")){title="Preparing audio tools";percent=11;}
        if(m.StartsWith("Preparing Python")){title="Setting up the private Python environment";percent=13;}
        if(m.StartsWith("Building locally")){banner.RefreshArt(GameRoot,IsModern());title="Configuring the Windows build";percent=18;}
        if(m.StartsWith("Generating assets/")){
            string key=m.Split('/')[1].Split('.')[0].Replace("_data","").Replace('_',' ');
            title="Importing "+key;percent=Math.Min(78,percent+7);
        }
        if(m.Contains("port_images.vcxproj")){title="Compiling game code";percent=87;}
        if(m=="window.cpp"){title="Building pvz2-windows.exe";percent=92;}
        if(m.StartsWith("Exporting the local soundtrack")){title="Preparing music for the Soundtrack menu";percent=96;}
        if(title!=null)Status(title,"You can minimize this window. The first build can take several minutes.",percent);
    }
    // Revisions have their own build cache. Keep file choices in the launcher's
    // .local directory, which the updater also reads when preparing a new revision.
    static void CopyInputs(string from,string to,string name){
        string dir=Path.Combine(to,".local"),target=Path.Combine(dir,name);
        Directory.CreateDirectory(dir);
        string tmp=Path.Combine(dir,Path.GetRandomFileName());
        try{
            File.Copy(Path.Combine(from,".local",name),tmp);
            if(File.Exists(target))File.Replace(tmp,target,null);
            else File.Move(tmp,target);
        }finally{File.Delete(tmp);}
    }
    async Task<int> Run(string arguments,bool updating){
        string work=updating?Root:GameRoot,version=VersionId;
        if(work!=Root&&version=="13.6.3"&&File.Exists(Path.Combine(Local,"paths.json")))
            CopyInputs(Root,work,"paths.json");
        var config=new ProcessStartInfo(tools.Python,"-u -B "+(updating?"updater.py ":"build.py ")+arguments){
            UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=work,
            RedirectStandardOutput=true,RedirectStandardError=true,
            StandardOutputEncoding=Encoding.UTF8,StandardErrorEncoding=Encoding.UTF8
        };
        config.EnvironmentVariables["PYTHONUTF8"]="1";
        if(!String.IsNullOrEmpty(tools.CMake))
            config.EnvironmentVariables["PATH"]=Path.GetDirectoryName(tools.CMake)+";"+config.EnvironmentVariables["PATH"];
        using(var process=new Process{StartInfo=config}){
            DataReceivedEventHandler onLine=(s,e)=>{
                if(!String.IsNullOrWhiteSpace(e.Data))BeginInvoke(new Action<string>(Line),e.Data);
            };
            process.OutputDataReceived+=onLine;process.ErrorDataReceived+=onLine;
            process.Start();process.BeginOutputReadLine();process.BeginErrorReadLine();
            await Task.Run(()=>process.WaitForExit());
            if(work!=Root&&process.ExitCode==0&&File.Exists(Path.Combine(work,GamePath(version))))
                CopyInputs(work,Root,version=="13.6.3"?"source.json":"paths.json");
            return process.ExitCode;
        }
    }
    async Task Build(bool updating=false){
        if(checking)return;
        if(busy || tools==null || !paths.All(File.Exists))return;
        string prompt="Build pvz2-windows.exe on this PC?\n\nSetup reads the selected APK and OBB locally. It may download NumPy and Pillow from PyPI and the vgmstream audio decoder from GitHub. Your game files stay on this PC.";
        if(updating)prompt="Download and build "+offers[VersionId].Label+" ("+(offers[VersionId].zip==null?"tagged source":offers[VersionId].zip.name+", "+Math.Ceiling(offers[VersionId].zip.size/1048576.0)+" MiB")+")"+" from DeadHaven-dev/PVZ2_WindowPort on GitHub?\n\nThis runs new source code on your PC. The current build stays in its own folder. Your APK and OBB stay local.\n\n"+prompt;
        if(tools.Missing.Count>0) prompt+="\n\nWindows Package Manager will also install these tools. You may see administrator prompts and large downloads.\n\n"+String.Join("\n",tools.Missing);
        if(MessageBox.Show(this,prompt,"Confirm local build",MessageBoxButtons.OKCancel,MessageBoxIcon.Information)!=DialogResult.OK)return;
        try{
            busy=true;RefreshHome();action.Text="Setting up…";output.Clear();
            Directory.CreateDirectory(Local);
            using(writer=new StreamWriter(logFile,false,Encoding.UTF8)){
                writer.AutoFlush=true;
                if(tools.Missing.Count>0){
                    Status("Installing build tools","Follow the Windows installer prompts.",1);
                    await tools.Install(Log);
                    tools=await Task.Run(()=>Toolchain.Inspect());
                    if(tools.Missing.Count>0)throw new InvalidOperationException("Restart the launcher to refresh installed tools. See README.md if this persists.");
                }
                action.Text=updating?"Updating…":"Building…";
                Status("Checking your copy","Reading the APK and OBB locally.",4);
                string args="--non-interactive --auto-decoder --apk "+Q(paths[0])+" --obb "+Q(paths[1]);
                if(updating)args=offers[VersionId].sha+" "+offers[VersionId].Key+" "+VersionId+" "+Q(paths[0])+" "+Q(paths[1]);
                int result=await Run(args,updating);
                if(result!=0 || !File.Exists(Game))
                    throw new InvalidOperationException("Build stopped. Check the message above and select Game files to try again.");
            }
            writer=null;
            if(updating){offers.Remove(VersionId);updateStatus="Up to date";}
            LoadIcon();banner.RefreshArt(GameRoot,IsModern());busy=false;RefreshHome();if(detail.Visible)ToggleLog();
        }catch(Exception ex){
            writer=null;
            if(updating){
                offers.Remove(VersionId);updateStatus="Update failed";
                busy=false;RefreshHome();Log(ex.Message);
                Status("Update failed",File.Exists(Game)?"Your previous game is still available. Check for updates to retry.":"Choose Check for updates to retry. See Build log for details.",0);
            }else Failure(ex);
        }
        finally{writer=null;}
    }
    [STAThread] static void Main(){
        bool first;
        using(var mutex=new Mutex(true,@"Local\PvZ2Windows_LocalLauncher",out first)){
            if(!first){MessageBox.Show("The launcher is already open.");return;}
            Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
            if(!File.Exists(Path.Combine(Root,"build.py")) || !File.Exists(Path.Combine(Root,@"source\CMakeLists.txt"))){
                MessageBox.Show("Extract the whole pvz2-windows folder before opening the launcher. Keep build.py and the source folder next to it.","Missing build files");
                return;
            }
            Application.Run(new Launcher());
        }
    }
}
