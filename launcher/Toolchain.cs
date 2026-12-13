using System;
using System.Diagnostics;
using System.IO;
using System.Collections.Generic;
using System.Threading.Tasks;
using Microsoft.Win32;

// Keep prerequisites outside the private game-data import. No system change
// takes place until the player explicitly chooses to install the missing tools.
sealed class Toolchain {
    internal string Python, CMake, VS;
    internal readonly List<string> Missing = new List<string>();
    const string VsPackage = "Microsoft.VisualStudio.2022.BuildTools";
    const string PyPackage = "Python.Python.3.12";
    const string CmakePackage = "Kitware.CMake";
    static string Query(string exe,string args) {
        if(String.IsNullOrEmpty(exe)) return null;
        try {
            using(var proc=Process.Start(new ProcessStartInfo(exe,args){
                CreateNoWindow=true,UseShellExecute=false,RedirectStandardOutput=true,RedirectStandardError=true
            })) {
                var text=proc.StandardOutput.ReadToEndAsync();
                proc.BeginErrorReadLine();
                if(!proc.WaitForExit(12000))return null;
                return proc.ExitCode==0 ? text.Result.Trim() : null;
            }
        } catch(System.ComponentModel.Win32Exception){return null;}
    }
    static string Locate(string name) {
        foreach(var entry in (Environment.GetEnvironmentVariable("PATH")??"").Split(';')){
            var dir=entry.Trim().Trim('"');
            if(!Path.IsPathRooted(dir))continue;
            var path=Path.Combine(dir,name);
            if(File.Exists(path))return path;
        }
        return null;
    }
    static string FindPython() {
        const string code="-c \"import sys;print(sys.executable if sys.version_info>=(3,12) and sys.maxsize>2**32 else '')\"";
        var py=Locate("py.exe");
        var found=Query(py,"-3.12 "+code);
        if(File.Exists(found))return found;
        found=Query(py,"-3 "+code);
        if(File.Exists(found))return found;
        foreach(string hive in new[]{"HKEY_CURRENT_USER","HKEY_LOCAL_MACHINE"}){
            string file=Registry.GetValue(hive+@"\Software\Python\PythonCore\3.12\InstallPath","ExecutablePath",null) as string;
            if(File.Exists(file) && File.Exists(Query(file,code)))return file;
        }
        var other=Locate("python.exe");
        if(other!=null && other.IndexOf("WindowsApps",StringComparison.OrdinalIgnoreCase)<0 && File.Exists(Query(other,code)))return other;
        return null;
    }
    internal static Toolchain Inspect() {
        var tools=new Toolchain();
        string pf86=Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86);
        string vswhere=Path.Combine(pf86,@"Microsoft Visual Studio\Installer\vswhere.exe");
        tools.VS=Query(vswhere,"-latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -version \"[17.0,18.0)\" -property installationPath -utf8");
        tools.Python=FindPython();
        tools.CMake=Locate("cmake.exe");
        string bundled=Path.Combine(tools.VS??"", @"Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe");
        string standalone=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),@"CMake\bin\cmake.exe");
        if(File.Exists(standalone))tools.CMake=standalone;
        if(!String.IsNullOrEmpty(tools.VS) && !File.Exists(tools.CMake) && File.Exists(bundled))tools.CMake=bundled;
        if(!File.Exists(tools.Python))tools.Missing.Add(PyPackage);
        if(!File.Exists(tools.CMake))tools.Missing.Add(CmakePackage);
        if(!Directory.Exists(tools.VS))tools.Missing.Add(VsPackage);
        return tools;
    }
    internal async Task Install(Action<string> log) {
        string winget=Locate("winget.exe");
        if(winget==null)throw new InvalidOperationException("App Installer is missing. See README.md for manual setup.");
        foreach(var package in Missing) {
            log("Installing "+package);
            var args="install --exact --id "+package+" --source winget --interactive";
            if(package==VsPackage)args+=" --override \"--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended\"";
            using(var p=Process.Start(new ProcessStartInfo(winget,args){UseShellExecute=true})){
                await Task.Run(()=>p.WaitForExit());
                if(p.ExitCode!=0)throw new InvalidOperationException("Setup did not finish for "+package+". Check the installer, then reopen the launcher.");
            }
        }
    }
}
