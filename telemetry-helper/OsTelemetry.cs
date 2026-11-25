using System.Net.NetworkInformation;
using System.Runtime.InteropServices;

sealed record OsTelemetry(float? DiskActivity, float? DownloadBytesPerSecond, float? UploadBytesPerSecond)
{
    static readonly object Sync = new();
    static readonly PdhDiskCounter Disk = new();
    static long previousReceived;
    static long previousSent;
    static long previousTimestamp;

    public static OsTelemetry Sample()
    {
        lock (Sync)
        {
            long received = 0, sent = 0;
            foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (adapter.OperationalStatus != OperationalStatus.Up ||
                    adapter.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                try
                {
                    var statistics = adapter.GetIPStatistics();
                    received += statistics.BytesReceived;
                    sent += statistics.BytesSent;
                }
                catch (NetworkInformationException) { }
            }

            var now = Environment.TickCount64;
            float? down = null, up = null;
            if (previousTimestamp > 0 && now > previousTimestamp)
            {
                var seconds = (now - previousTimestamp) / 1000f;
                down = Math.Max(0, received - previousReceived) / seconds;
                up = Math.Max(0, sent - previousSent) / seconds;
            }
            previousReceived = received;
            previousSent = sent;
            previousTimestamp = now;
            return new OsTelemetry(Disk.Read(), down, up);
        }
    }
}

sealed class PdhDiskCounter
{
    const uint PdhFmtDouble = 0x00000200;
    IntPtr query;
    IntPtr counter;
    bool ready;

    public PdhDiskCounter()
    {
        if (PdhOpenQueryW(null, UIntPtr.Zero, out query) != 0) return;
        if (PdhAddEnglishCounterW(query, @"\PhysicalDisk(_Total)\% Disk Time", UIntPtr.Zero, out counter) != 0) return;
        ready = PdhCollectQueryData(query) == 0;
    }

    public float? Read()
    {
        if (!ready || PdhCollectQueryData(query) != 0) return null;
        if (PdhGetFormattedCounterValue(counter, PdhFmtDouble, out _, out var value) != 0) return null;
        return (float)Math.Clamp(value.doubleValue, 0d, 100d);
    }

    [StructLayout(LayoutKind.Explicit)]
    struct PdhFmtCounterValue
    {
        [FieldOffset(0)] public uint status;
        [FieldOffset(8)] public double doubleValue;
    }

    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    static extern uint PdhOpenQueryW(string? source, UIntPtr userData, out IntPtr query);
    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    static extern uint PdhAddEnglishCounterW(IntPtr query, string path, UIntPtr userData, out IntPtr counter);
    [DllImport("pdh.dll")]
    static extern uint PdhCollectQueryData(IntPtr query);
    [DllImport("pdh.dll")]
    static extern uint PdhGetFormattedCounterValue(IntPtr counter, uint format, out uint type, out PdhFmtCounterValue value);
}


