using System;
using System.IO;

// Small .NET assembly executed IN MEMORY by cb_donut.exe via
// ICLRRuntimeHost::ExecuteInDefaultAppDomain (ICLRRuntimeHost / corclr.dll).
// Never runs as its own process - the native loader hosts the CLR.
public static class CbPayload
{
    public static int Main(string[] args)
    {
        if ((args != null && args.Length > 0 && args[0] == "CbPayload.Run") || (args == null || args.Length == 0))
            return Run();
        Console.WriteLine("CB_PAYLOAD unknown arg: " + string.Join(",", args));
        return 1;
    }

    public static int Run()
    {
        string path = @"C:\Users\Public\donut_dotnet_canary.txt";
        File.WriteAllText(path, "DOTNET_IN_MEMORY_OK");
        Console.WriteLine("CB_PAYLOAD_RAN canary=" + path);
        return 0;
    }
}
