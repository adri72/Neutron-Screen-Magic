using System.Globalization;
using System.Text;
using LibreHardwareMonitor.Hardware;

if (args.Length != 1)
{
    Console.Error.WriteLine("Usage: NeutronTelemetryHelper <output-file>");
    return 2;
}

var outputPath = Path.GetFullPath(args[0]);
var stopPath = outputPath + ".stop";
var outputDirectory = Path.GetDirectoryName(outputPath);
if (!string.IsNullOrEmpty(outputDirectory)) Directory.CreateDirectory(outputDirectory);
try { File.Delete(stopPath); } catch { }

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

computer.Open();
var visitor = new UpdateVisitor();
using var stop = new CancellationTokenSource();
Console.CancelKeyPress += (_, eventArgs) => { eventArgs.Cancel = true; stop.Cancel(); };

while (!stop.IsCancellationRequested && !File.Exists(stopPath))
{
    try
    {
        computer.Accept(visitor);
        var snapshot = SensorSnapshot.Read(computer);
        var tempPath = outputPath + ".tmp";
        File.WriteAllText(tempPath, snapshot.ToIni(), Encoding.Unicode);
        File.Move(tempPath, outputPath, true);
    }
    catch (Exception ex)
    {
        try { File.WriteAllText(outputPath + ".error", ex.Message); } catch { }
    }

    try { await Task.Delay(TimeSpan.FromSeconds(2), stop.Token); }
    catch (OperationCanceledException) { }
}

try { computer.Close(); } catch { }
try { File.Delete(stopPath); } catch { }
return 0;

sealed class UpdateVisitor : IVisitor
{
    public void VisitComputer(IComputer computer) => computer.Traverse(this);
    public void VisitHardware(IHardware hardware)
    {
        hardware.Update();
        foreach (var subHardware in hardware.SubHardware) subHardware.Accept(this);
    }
    public void VisitSensor(ISensor sensor) { }
    public void VisitParameter(IParameter parameter) { }
}

sealed record SensorSnapshot(
    float? CpuTemperature, float? CpuLoad, float? CpuPower, float? CpuFan,
    float? GpuTemperature, float? GpuLoad, float? GpuPower, float? GpuFan,
    float? MemoryLoad, float? MemoryUsed,
    float? StorageLoad, float? NetworkDownload, float? NetworkUpload,
    IReadOnlyList<FanReading> Fans)
{
    public static SensorSnapshot Read(Computer computer)
    {
        var sensors = Flatten(computer.Hardware).Where(s => s.Value.HasValue).ToList();

        ISensor? FindSensor(HardwareType[] hardware, SensorType type, params string[] preferredNames)
        {
            var candidates = sensors.Where(x => hardware.Contains(x.Hardware.HardwareType) && x.SensorType == type).ToList();
            foreach (var preferred in preferredNames)
            {
                var match = candidates.FirstOrDefault(x => x.Name.Contains(preferred, StringComparison.OrdinalIgnoreCase));
                if (match?.Value is not null) return match;
            }
            return candidates.FirstOrDefault();
        }

        float? Find(HardwareType[] hardware, SensorType type, bool requirePositive = false, params string[] preferredNames)
        {
            var value = FindSensor(hardware, type, preferredNames)?.Value;
            return value.HasValue && (!requirePositive || value.Value > 0.01f) ? value : null;
        }

        var cpu = new[] { HardwareType.Cpu };
        var gpu = new[] { HardwareType.GpuAmd, HardwareType.GpuIntel, HardwareType.GpuNvidia };
        var memory = new[] { HardwareType.Memory };
        var storage = new[] { HardwareType.Storage };
        var network = new[] { HardwareType.Network };
        var boards = new[] { HardwareType.Motherboard, HardwareType.SuperIO, HardwareType.Cooler };

        var cpuFanSensor = FindSensor(boards, SensorType.Fan, "CPU", "Fan #1");
        var gpuFanSensor = FindSensor(gpu, SensorType.Fan, "GPU Fan", "Fan");
        var fanReadings = sensors
            .Where(sensor => sensor.SensorType == SensorType.Fan &&
                             !ReferenceEquals(sensor, cpuFanSensor) &&
                             !ReferenceEquals(sensor, gpuFanSensor))
            .Select(sensor => new FanReading(FanName(sensor), sensor.Value!.Value))
            .GroupBy(fan => fan.Name, StringComparer.OrdinalIgnoreCase)
            .SelectMany(group => group.Select((fan, index) => index == 0 ? fan : fan with { Name = $"{fan.Name} #{index + 1}" }))
            .OrderBy(fan => FanOrder(fan.Name))
            .ThenBy(fan => fan.Name, StringComparer.OrdinalIgnoreCase)
            .ToList();

        return new SensorSnapshot(
            Find(cpu, SensorType.Temperature, true, "CPU Package", "Core Average", "Core Max"),
            Find(cpu, SensorType.Load, false, "CPU Total", "Total"),
            Find(cpu, SensorType.Power, true, "CPU Package", "Package"),
            cpuFanSensor?.Value,
            Find(gpu, SensorType.Temperature, true, "GPU Core", "Core"),
            Find(gpu, SensorType.Load, false, "GPU Core", "Core"),
            Find(gpu, SensorType.Power, true, "GPU Package", "Total", "Power"),
            gpuFanSensor?.Value,
            Find(memory, SensorType.Load, false, "Memory", "Used"),
            Find(memory, SensorType.Data, false, "Memory Used", "Used"),
            Find(storage, SensorType.Load, false, "Total Activity", "Activity"),
            Find(network, SensorType.Throughput, false, "Download Speed"),
            Find(network, SensorType.Throughput, false, "Upload Speed"),
            fanReadings);

        static string FanName(ISensor sensor)
        {
            var sensorName = sensor.Name.Trim();
            var hardwareName = sensor.Hardware.Name.Trim();
            if (sensorName.Contains("GPU", StringComparison.OrdinalIgnoreCase) ||
                sensorName.Contains("CPU", StringComparison.OrdinalIgnoreCase) ||
                sensorName.Contains("Pump", StringComparison.OrdinalIgnoreCase)) return sensorName;
            return string.Equals(sensorName, hardwareName, StringComparison.OrdinalIgnoreCase)
                ? sensorName
                : $"{hardwareName} — {sensorName}";
        }

        static int FanOrder(string name) =>
            name.Contains("CPU", StringComparison.OrdinalIgnoreCase) ? 0 :
            name.Contains("Pump", StringComparison.OrdinalIgnoreCase) ? 1 :
            name.Contains("GPU", StringComparison.OrdinalIgnoreCase) ? 2 : 3;
    }

    static IEnumerable<ISensor> Flatten(IEnumerable<IHardware> hardware)
    {
        foreach (var item in hardware)
        {
            foreach (var sensor in item.Sensors) yield return sensor;
            foreach (var sensor in Flatten(item.SubHardware)) yield return sensor;
        }
    }

    public string ToIni()
    {
        var builder = new StringBuilder();
        builder.AppendLine("[Telemetry]");
        Add("CpuTemperature", CpuTemperature);
        Add("CpuLoad", CpuLoad);
        Add("CpuPower", CpuPower);
        Add("CpuFan", CpuFan);
        Add("GpuTemperature", GpuTemperature);
        Add("GpuLoad", GpuLoad);
        Add("GpuPower", GpuPower);
        Add("GpuFan", GpuFan);
        Add("MemoryLoad", MemoryLoad);
        Add("MemoryUsed", MemoryUsed);
        Add("StorageLoad", StorageLoad);
        Add("NetworkDownload", NetworkDownload);
        Add("NetworkUpload", NetworkUpload);
        builder.AppendLine($"FanCount={Fans.Count}");
        for (var index = 0; index < Fans.Count; index++)
        {
            builder.AppendLine($"Fan{index + 1}Name={Sanitize(Fans[index].Name)}");
            builder.AppendLine($"Fan{index + 1}Rpm={Fans[index].Rpm.ToString("0", CultureInfo.InvariantCulture)}");
        }
        builder.AppendLine($"Updated={DateTimeOffset.UtcNow.ToUnixTimeSeconds()}");
        return builder.ToString();

        void Add(string name, float? value)
        {
            if (value.HasValue) builder.AppendLine($"{name}={value.Value.ToString("0.###", CultureInfo.InvariantCulture)}");
        }

        static string Sanitize(string value) => value.Replace("\r", " ").Replace("\n", " ").Replace("=", "-");
    }
}

sealed record FanReading(string Name, float Rpm);
