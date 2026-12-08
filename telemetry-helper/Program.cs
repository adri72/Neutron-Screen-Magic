using System.Diagnostics;
using System.Text;
using LibreHardwareMonitor.Hardware;

if (args.Length != 2 || !int.TryParse(args[1], out var parentId))
{
    Console.Error.WriteLine("Usage: NeutronTelemetryHelper <output-file> <parent-pid>");
    return 2;
}

Process owner;
try
{
    owner = Process.GetProcessById(parentId);
    _ = owner.Handle; // Bind to this process even if Windows later reuses its PID.
}
catch (ArgumentException) { return 0; }
using var ownerLifetime = owner;
var outputPath = Path.GetFullPath(args[0]);
var stopPath = outputPath + ".stop";
var outputDirectory = Path.GetDirectoryName(outputPath);
if (!string.IsNullOrEmpty(outputDirectory)) Directory.CreateDirectory(outputDirectory);

var computer = new Computer
{
    IsCpuEnabled = true,
    IsGpuEnabled = true,
    IsMemoryEnabled = true,
    IsMotherboardEnabled = true,
    IsControllerEnabled = true,
    IsStorageEnabled = true,
    IsNetworkEnabled = true
};

try
{
    computer.Open();
    var visitor = new UpdateVisitor();
    using var stop = new CancellationTokenSource();
    Console.CancelKeyPress += (_, eventArgs) => { eventArgs.Cancel = true; stop.Cancel(); };

    while (!owner.HasExited && !stop.IsCancellationRequested && !File.Exists(stopPath))
    {
        try
        {
            computer.Accept(visitor);
            var snapshot = SensorSnapshot.Read(computer);
            // Replace the whole INI so the display never reads a half-written sample.
            var tempPath = outputPath + ".tmp";
            File.WriteAllText(tempPath, snapshot.ToIni(), Encoding.Unicode);
            File.Move(tempPath, outputPath, true);
        }
        catch (Exception ex)
        {
            try { File.WriteAllText(outputPath + ".error", ex.Message); } catch { }
        }

        try { await Task.Delay(TimeSpan.FromSeconds(1), stop.Token); }
        catch (OperationCanceledException) { }
    }
}
finally
{
    try { computer.Close(); } catch { }
}
try { File.Delete(stopPath); } catch { }
return 0;
