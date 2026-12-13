using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;
using System.Drawing;
using System.Linq;
using System.Text;
using System.Diagnostics;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Web.Script.Serialization;

sealed class Launcher : Form {
    static Color C(string hex) {return ColorTranslator.FromHtml("#"+hex);}
    static readonly Color Navy=C("0D1D2A"), PanelColor=C("182F41"), Pale=C("ACBDCB"), Mint=C("89EDC6"), Gold=C("FFD288");
    static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Game=Path.Combine(Root,@"build\Release\pvz2-windows.exe");
    static readonly string Local=Path.Combine(Root,".local");
    readonly string[] paths={"",""};
    readonly Label[] files=new Label[2];
    readonly Button[] browse=new Button[2];
    readonly ToolTip tips=new ToolTip();
    readonly Banner banner=new Banner();
    readonly ProgressBar progress=new ProgressBar();
    readonly TextBox output=new TextBox();
    readonly Panel detail=new Panel();
    readonly Button action, rebuild, logButton, folder;
    readonly Label headline, note, state;
    Toolchain tools;
    bool busy,playing;
    string logFile=Path.Combine(Local,"launcher.log");
    StreamWriter writer;
    static string Q(string input){return "\""+input+"\"";}
    Label Write(Control parent,string text,int x,int y,int w,int h,float size,Color ink,bool bold=false){
        Label l=new Label {Text=text,Bounds=new Rectangle(x,y,w,h),Font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular),
          ForeColor=ink,BackColor=Color.Transparent,AutoEllipsis=true,TextAlign=ContentAlignment.MiddleLeft,UseMnemonic=false};
        parent.Controls.Add(l);return l;
    }
    Button Make(Control parent,string text,int x,int y,int w,int h,bool primary=false){
        Button b=new Button {Text=text,Bounds=new Rectangle(x,y,w,h),Font=new Font("Segoe UI",primary?12:10,FontStyle.Bold),
          BackColor=primary?Mint:C("27465C"),ForeColor=primary?Navy:Color.White,Cursor=Cursors.Hand,FlatStyle=FlatStyle.Flat};
        b.FlatAppearance.BorderSize=0;b.FlatAppearance.MouseOverBackColor=primary?C("B2F9DC"):C("375C71");
        parent.Controls.Add(b);return b;
    }
    internal Launcher(){
        Text="pvz2-windows  |  Launcher";ClientSize=new Size(940,610);StartPosition=FormStartPosition.CenterScreen;
        LoadIcon();
        BackColor=Navy;DoubleBuffered=true;FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        Font=new Font("Segoe UI",10);AutoScaleMode=AutoScaleMode.None;AllowDrop=true;
        Controls.Add(banner);
        Write(this,"Your game files",34,202,430,34,15,Color.White,true);
        state=Write(this,"Checking build tools…",434,202,468,34,10,Mint,true);
        state.TextAlign=ContentAlignment.MiddleRight;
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
                using(var dialog=new OpenFileDialog{Title=i==0?"Select the 1.6.2 North America APK":"Select the main.7 North America OBB",
                     Filter="Game file (*."+ext+")|*."+ext,CheckFileExists=true,RestoreDirectory=true}){
                    if(dialog.ShowDialog(this)==DialogResult.OK)SelectFile(dialog.FileName);
                }
            };
        }
        headline=Write(this,"Checking local installation…",34,414,860,32,13,Color.White,true);
        note=Write(this,"",35,447,866,28,10,Pale);
        progress.SetBounds(36,486,868,6);Controls.Add(progress);
        logButton=Make(this,"Build log",36,523,112,50);logButton.Click+=delegate{ToggleLog();};
        folder=Make(this,"Game folder",160,523,138,50);
        folder.Click+=delegate{Process.Start("explorer.exe",Q(Path.GetDirectoryName(Game)));};
        rebuild=Make(this,"Rebuild",490,523,135,50);
        rebuild.Click+=async delegate{await Build();};
        action=Make(this,"Checking…",637,523,267,50,true);action.Enabled=false;
        action.Click+=async delegate{if(File.Exists(Game))await Play();else await Build();};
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
                tools=await Task.Run(()=>Toolchain.Inspect());
                RefreshHome();
                Log("Launcher ready. "+state.Text);
            }catch(Exception ex){Failure(ex);}
        };
        RefreshHome();
    }
    void LoadIcon(){
        string path=Path.Combine(Root,@"build\assets\pvz2.ico");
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
    void LoadPaths(){
        var saved=new Dictionary<string,string>();
        var cache=Path.Combine(Local,"paths.json");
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
            files[i].Text=File.Exists(paths[i])?Path.GetFileName(paths[i]):i==0?"Select your Android application":"Select your main.7 expansion";
            tips.SetToolTip(files[i],paths[i]);browse[i].Enabled=!busy;
        }
        rebuild.Visible=ready;rebuild.Enabled=!busy && tools!=null && both;folder.Visible=ready;
        action.Enabled=!busy && (ready || (tools!=null && both));
        if(busy)return;
        bool missing=tools!=null && tools.Missing.Count>0;
        if(tools!=null){
            state.Text=missing?tools.Missing.Count+" prerequisite(s) missing":"Build tools detected";
            state.ForeColor=missing?Gold:Mint;
        }
        action.Text=ready?"Play":missing?"Set up && build":"Build game";
        if(ready)Status("Ready to play","Local build   /   "+File.GetLastWriteTime(Game).ToString("MMM d, yyyy   h:mm tt")+"     •     Rebuild after updating the source.",100);
        else if(!both)Status("Waiting for your copy","Use the 1.6.2 North America release and its matching expansion.",0);
        else Status("Ready to build","Setup verifies both files, prepares the tools and builds a private Windows copy.",0);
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
    async Task Play(){
        try{
            busy=true;playing=true;RefreshHome();action.Text="Playing";
            Status("Game running","Close the game to return to the launcher.",100);
            using(var game=Process.Start(new ProcessStartInfo(Game){WorkingDirectory=Path.GetDirectoryName(Game),UseShellExecute=false})){
                WindowState=FormWindowState.Minimized;
                await Task.Run(()=>game.WaitForExit());
                if(IsDisposed)return;
                WindowState=FormWindowState.Normal;Activate();busy=false;playing=false;RefreshHome();
                if(game.ExitCode!=0)Status("The game closed unexpectedly","Exit code "+game.ExitCode+". See the build log or try rebuilding.",0);
            }
        }catch(Exception ex){playing=false;Failure(ex);}
    }
    void Line(string message){
        Log(message);
        string title=null;
        int percent=progress.Value;
        string m=message.Trim();
        if(m.StartsWith("Verified ")){title="Verifying game files";percent=8;}
        if(m.StartsWith("Downloading")){title="Preparing audio tools";percent=11;}
        if(m.StartsWith("Preparing Python")){title="Setting up the private Python environment";percent=13;}
        if(m.StartsWith("Building locally")){banner.RefreshArt();title="Configuring the Windows build";percent=18;}
        if(m.StartsWith("Generating assets/")){
            string key=m.Split('/')[1].Split('.')[0].Replace("_data","").Replace('_',' ');
            title="Importing "+key;percent=Math.Min(78,percent+7);
        }
        if(m.Contains("port_images.vcxproj")){title="Compiling game code";percent=87;}
        if(m=="window.cpp"){title="Building pvz2-windows.exe";percent=92;}
        if(m.StartsWith("Exporting the local soundtrack")){title="Preparing music for the Soundtrack menu";percent=96;}
        if(title!=null)Status(title,"You can minimize this window. The first build can take several minutes.",percent);
    }
    async Task<int> Run(string arguments){
        var config=new ProcessStartInfo(tools.Python,"-u -B build.py "+arguments){
            UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=Root,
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
            return process.ExitCode;
        }
    }
    async Task Build(){
        if(busy || tools==null || !paths.All(File.Exists))return;
        string prompt="Build pvz2-windows.exe on this PC?\n\nSetup reads the selected APK and OBB locally. It may download NumPy and Pillow from PyPI and the vgmstream audio decoder from GitHub. Your game files stay on this PC.";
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
                action.Text="Building…";
                Status("Checking your copy","Reading the APK and OBB locally.",4);
                string args="--non-interactive --auto-decoder --apk "+Q(paths[0])+" --obb "+Q(paths[1]);
                int result=await Run(args);
                if(result!=0 || !File.Exists(Game))
                    throw new InvalidOperationException("Build stopped. Check the message above and select Game files to try again.");
            }
            LoadIcon();banner.RefreshArt();busy=false;RefreshHome();if(detail.Visible)ToggleLog();
        }catch(Exception ex){writer=null;Failure(ex);}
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
