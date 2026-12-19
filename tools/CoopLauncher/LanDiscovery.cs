using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

namespace ZeroHourCoopLauncher
{
    /// <summary>
    /// Discovers local Zero Hour lobbies via UDP LAN broadcast (port 18089) plus localhost probe.
    /// </summary>
    public static class LanDiscovery
    {
        private static readonly JavaScriptSerializer Ser = new JavaScriptSerializer();

        public static Task<List<DiscoveredServerInfo>> DiscoverAsync(LocalLobbyServer selfHost, string extraManualAddr = "", int timeoutMs = 650)
        {
            return Task.Run(() => Discover(selfHost, extraManualAddr, timeoutMs));
        }

        public static List<DiscoveredServerInfo> Discover(LocalLobbyServer selfHost, string extraManualAddr = "", int timeoutMs = 650)
        {
            var found = new Dictionary<string, DiscoveredServerInfo>(StringComparer.OrdinalIgnoreCase);

            // 1. Always include our own running local lobby first (if active)
            if (selfHost != null && selfHost.IsRunning)
            {
                string addr = "127.0.0.1:" + selfHost.HttpPort;
                var st = VdsClient.FetchStatus(addr, "", selfHost.AdminToken, 500);
                if (st.Online && st.Lobby != null)
                {
                    found[addr] = new DiscoveredServerInfo
                    {
                        Address = addr,
                        Name = st.ServerName,
                        State = st.State,
                        Map = st.Lobby.Map,
                        Mod = st.Lobby.Mod,
                        HumansClaimed = st.Lobby.Slots.Count(s => s.IsClaimed),
                        HumanSlots = st.Lobby.Slots.Count(s => s.IsHuman),
                        TotalSlots = st.Lobby.Slots.Count,
                        PingMs = st.PingMs,
                        IsSelfHosted = true
                    };
                }
            }

            // 2. UDP broadcast probe on LAN subnets (port 18089)
            try
            {
                using (var udp = new UdpClient())
                {
                    udp.EnableBroadcast = true;
                    udp.Client.ReceiveTimeout = 200;
                    byte[] probe = Encoding.UTF8.GetBytes("ZH_DISCOVER_V1");

                    var targets = new HashSet<string> { "255.255.255.255", "127.0.0.1" };
                    try
                    {
                        foreach (var ni in NetworkInterface.GetAllNetworkInterfaces())
                        {
                            if (ni.OperationalStatus != OperationalStatus.Up) continue;
                            foreach (var ua in ni.GetIPProperties().UnicastAddresses)
                            {
                                if (ua.Address.AddressFamily != AddressFamily.InterNetwork || ua.IPv4Mask == null) continue;
                                byte[] ipB = ua.Address.GetAddressBytes();
                                byte[] maskB = ua.IPv4Mask.GetAddressBytes();
                                byte[] bcast = new byte[4];
                                for (int i = 0; i < 4; i++) bcast[i] = (byte)(ipB[i] | ~maskB[i]);
                                targets.Add(new IPAddress(bcast).ToString());
                            }
                        }
                    }
                    catch { }

                    var sw = Stopwatch.StartNew();
                    foreach (var ipStr in targets)
                    {
                        try { udp.Send(probe, probe.Length, ipStr, LocalLobbyServer.DiscoveryPort); } catch { }
                    }

                    var localIps = new HashSet<string>(SystemHelper.GetLocalAddresses().Select(a => a.Ip), StringComparer.OrdinalIgnoreCase);
                    localIps.Add("127.0.0.1");
                    // TheSuperHackers @bugfix QA 2026-12-19 GetLocalAddresses hides virtual adapters (Hyper-V/WSL), so our
                    // own lobby answering on one of them was listed a second time as a remote lobby.
                    try
                    {
                        foreach (var ni in NetworkInterface.GetAllNetworkInterfaces())
                            foreach (var ua in ni.GetIPProperties().UnicastAddresses)
                                if (ua.Address.AddressFamily == AddressFamily.InterNetwork) localIps.Add(ua.Address.ToString());
                    }
                    catch { }
                    var seenInstances = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                    if (selfHost != null && selfHost.IsRunning && found.ContainsKey("127.0.0.1:" + selfHost.HttpPort)) seenInstances.Add(selfHost.InstanceId);

                    while (sw.ElapsedMilliseconds < timeoutMs)
                    {
                        try
                        {
                            IPEndPoint remote = new IPEndPoint(IPAddress.Any, 0);
                            byte[] data = udp.Receive(ref remote);
                            var dict = Ser.Deserialize<Dictionary<string, object>>(Encoding.UTF8.GetString(data));
                            if (dict == null) continue;
                            string type = GetStr(dict, "type", "");
                            if (type != "ZH_LOBBY_V1") continue;
                            int httpPort = GetInt(dict, "httpPort", 8088);
                            string remoteIp = remote.Address.ToString();
                            bool isLocalPc = localIps.Contains(remoteIp);
                            string addr = (isLocalPc ? "127.0.0.1" : remoteIp) + ":" + httpPort;
                            if (found.ContainsKey(addr)) continue;
                            string instanceId = GetStr(dict, "instanceId", "");
                            if (instanceId.Length > 0 && !seenInstances.Add(instanceId)) continue;

                            found[addr] = new DiscoveredServerInfo
                            {
                                Address = addr,
                                Name = GetStr(dict, "name", "Local Lobby"),
                                State = GetStr(dict, "state", "idle"),
                                Map = GetStr(dict, "map", ""),
                                Mod = GetStr(dict, "mod", ""),
                                HumansClaimed = GetInt(dict, "humansClaimed", 0),
                                HumanSlots = GetInt(dict, "humanSlots", 0),
                                TotalSlots = GetInt(dict, "totalSlots", 0),
                                PingMs = (int)sw.ElapsedMilliseconds,
                                IsSelfHosted = selfHost != null && selfHost.IsRunning && isLocalPc && httpPort == selfHost.HttpPort
                            };
                        }
                        catch (SocketException)
                        {
                            // Receive timeout window tick
                        }
                        catch { break; }
                    }
                }
            }
            catch { }

            // 3. Direct probe of localhost:8088 and optional last manual LAN/ZeroTier address
            var extraProbes = new List<string> { "127.0.0.1:8088" };
            if (!string.IsNullOrWhiteSpace(extraManualAddr)) extraProbes.Add(extraManualAddr.Trim());
            foreach (var probeAddr in extraProbes)
            {
                string norm = probeAddr.Contains(":") ? probeAddr : (probeAddr + ":8088");
                if (found.ContainsKey(norm)) continue;
                var st = VdsClient.FetchStatus(norm, "", "", 400);
                if (st.Online && st.Lobby != null)
                {
                    found[norm] = new DiscoveredServerInfo
                    {
                        Address = norm,
                        Name = st.ServerName,
                        State = st.State,
                        Map = st.Lobby.Map,
                        Mod = st.Lobby.Mod,
                        HumansClaimed = st.Lobby.Slots.Count(s => s.IsClaimed),
                        HumanSlots = st.Lobby.Slots.Count(s => s.IsHuman),
                        TotalSlots = st.Lobby.Slots.Count,
                        PingMs = st.PingMs,
                        IsSelfHosted = false
                    };
                }
            }

            return found.Values
                .OrderByDescending(s => s.IsSelfHosted ? 1 : 0)
                .ThenBy(s => s.PingMs)
                .ToList();
        }

        private static string GetStr(Dictionary<string, object> d, string k, string def)
        {
            object v;
            return d.TryGetValue(k, out v) && v != null ? Convert.ToString(v) : def;
        }

        private static int GetInt(Dictionary<string, object> d, string k, int def)
        {
            object v; int n;
            return d.TryGetValue(k, out v) && v != null && int.TryParse(Convert.ToString(v), out n) ? n : def;
        }
    }
}
