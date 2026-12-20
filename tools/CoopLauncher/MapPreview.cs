using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace ZeroHourCoopLauncher
{
    // TheSuperHackers @feature QA 2026-12-20 Map preview like the original lobby: the "<map>.tga" WorldBuilder puts next
    // to each map (inside MapsZH.big / the mod's archives, or beside a user map in Documents), decoded here because
    // WPF has no TGA codec.
    public static class MapPreview
    {
        private sealed class Entry { public long Offset; public int Size; }

        private static readonly Dictionary<string, Dictionary<string, Entry>> _index =
            new Dictionary<string, Dictionary<string, Entry>>(StringComparer.OrdinalIgnoreCase);
        private static readonly Dictionary<string, BitmapSource> _cache =
            new Dictionary<string, BitmapSource>(StringComparer.OrdinalIgnoreCase);

        public static BitmapSource Load(string gameDir, ModInfo mod, MapEntry map)
        {
            if (map == null || string.IsNullOrEmpty(map.CanonicalPath)) return null;
            string key = (mod != null ? mod.RelativeOrFullPath : "") + "|" + map.CanonicalPath;
            BitmapSource cached;
            if (_cache.TryGetValue(key, out cached)) return cached;

            BitmapSource bmp = null;
            try
            {
                string tgaRel = Path.ChangeExtension(map.CanonicalPath.Replace('/', '\\'), ".tga");
                byte[] data = null;
                if (Path.IsPathRooted(tgaRel))
                {
                    if (File.Exists(tgaRel)) data = File.ReadAllBytes(tgaRel);
                }
                else
                {
                    foreach (var arch in ArchiveOrder(gameDir, mod))
                    {
                        data = ReadFromArchive(arch, tgaRel);
                        if (data != null) break;
                    }
                    if (data == null)
                    {
                        string docs = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                            "Command and Conquer Generals Zero Hour Data");
                        string p = Path.Combine(docs, tgaRel);
                        if (File.Exists(p)) data = File.ReadAllBytes(p);
                    }
                }
                if (data != null) bmp = DecodeTga(data);
            }
            catch { bmp = null; }
            _cache[key] = bmp;
            return bmp;
        }

        // Highest priority first: the mod's archives ("!!Patch" before "!Base"), then the game's MapsZH.big.
        private static IEnumerable<string> ArchiveOrder(string gameDir, ModInfo mod)
        {
            if (mod != null && !string.IsNullOrEmpty(mod.RelativeOrFullPath) && !string.IsNullOrEmpty(gameDir))
            {
                string root = Path.IsPathRooted(mod.RelativeOrFullPath) ? mod.RelativeOrFullPath : Path.Combine(gameDir, mod.RelativeOrFullPath);
                if (Directory.Exists(root))
                {
                    foreach (var f in Directory.GetFiles(root)
                        .Where(f => f.EndsWith(".gib", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".big", StringComparison.OrdinalIgnoreCase))
                        .OrderBy(Path.GetFileName, StringComparer.Ordinal))
                        yield return f;
                }
                else if (File.Exists(root)) yield return root;
            }
            if (!string.IsNullOrEmpty(gameDir))
            {
                string maps = Path.Combine(gameDir, "MapsZH.big");
                if (File.Exists(maps)) yield return maps;
            }
        }

        private static uint BE32(byte[] b, int o) { return ((uint)b[o] << 24) | ((uint)b[o + 1] << 16) | ((uint)b[o + 2] << 8) | b[o + 3]; }

        private static byte[] ReadFromArchive(string archive, string name)
        {
            Dictionary<string, Entry> idx;
            if (!_index.TryGetValue(archive, out idx))
            {
                idx = new Dictionary<string, Entry>(StringComparer.OrdinalIgnoreCase);
                try
                {
                    using (var fs = File.OpenRead(archive))
                    {
                        var head = new byte[16];
                        if (fs.Read(head, 0, 16) == 16 && (Encoding.ASCII.GetString(head, 0, 4) == "BIGF" || Encoding.ASCII.GetString(head, 0, 4) == "BIG4"))
                        {
                            uint count = BE32(head, 8), first = BE32(head, 12);
                            if (count < 200000 && first > 16 && first < 64 * 1024 * 1024)
                            {
                                var table = new byte[first - 16];
                                fs.Read(table, 0, table.Length);
                                int p = 0;
                                for (uint i = 0; i < count && p + 8 < table.Length; i++)
                                {
                                    uint off = BE32(table, p), size = BE32(table, p + 4);
                                    p += 8;
                                    int s = p;
                                    while (p < table.Length && table[p] != 0) p++;
                                    string n = Encoding.ASCII.GetString(table, s, p - s);
                                    p++;
                                    if (n.EndsWith(".tga", StringComparison.OrdinalIgnoreCase) && n.StartsWith("maps", StringComparison.OrdinalIgnoreCase))
                                        idx[n.Replace('/', '\\')] = new Entry { Offset = off, Size = (int)size };
                                }
                            }
                        }
                    }
                }
                catch { }
                _index[archive] = idx;
            }
            Entry e;
            if (!idx.TryGetValue(name, out e) || e.Size <= 18 || e.Size > 16 * 1024 * 1024) return null;
            using (var fs = File.OpenRead(archive))
            {
                fs.Seek(e.Offset, SeekOrigin.Begin);
                var buf = new byte[e.Size];
                int got = 0;
                while (got < buf.Length)
                {
                    int n = fs.Read(buf, got, buf.Length - got);
                    if (n <= 0) return null;
                    got += n;
                }
                return buf;
            }
        }

        // Truecolor TGA (types 2 and 10), 24 or 32 bit.
        public static BitmapSource DecodeTga(byte[] d)
        {
            if (d == null || d.Length < 18) return null;
            int idLen = d[0], cmapType = d[1], type = d[2];
            int cmapLen = d[5] | (d[6] << 8), cmapBits = d[7];
            int w = d[12] | (d[13] << 8), h = d[14] | (d[15] << 8), bpp = d[16], desc = d[17];
            if ((type != 2 && type != 10) || (bpp != 24 && bpp != 32) || w <= 0 || h <= 0 || w > 4096 || h > 4096) return null;
            int bytes = bpp / 8;
            int pos = 18 + idLen + (cmapType == 1 ? cmapLen * ((cmapBits + 7) / 8) : 0);
            var px = new byte[w * h * 4];
            int total = w * h, i = 0;
            Action<int> put = src =>
            {
                px[i * 4] = d[src]; px[i * 4 + 1] = d[src + 1]; px[i * 4 + 2] = d[src + 2];
                px[i * 4 + 3] = 255; // previews are opaque; their alpha is not a mask
                i++;
            };
            if (type == 2)
            {
                if (pos + total * bytes > d.Length) return null;
                for (int k = 0; k < total; k++) put(pos + k * bytes);
            }
            else
            {
                while (i < total && pos < d.Length)
                {
                    int hdr = d[pos++];
                    int n = (hdr & 0x7F) + 1;
                    if ((hdr & 0x80) != 0)
                    {
                        if (pos + bytes > d.Length) break;
                        for (int k = 0; k < n && i < total; k++) put(pos);
                        pos += bytes;
                    }
                    else
                    {
                        if (pos + n * bytes > d.Length) break;
                        for (int k = 0; k < n && i < total; k++) put(pos + k * bytes);
                        pos += n * bytes;
                    }
                }
            }
            // Bottom-up unless the descriptor says top-left origin.
            if ((desc & 0x20) == 0)
            {
                int stride = w * 4;
                var row = new byte[stride];
                for (int y = 0; y < h / 2; y++)
                {
                    Buffer.BlockCopy(px, y * stride, row, 0, stride);
                    Buffer.BlockCopy(px, (h - 1 - y) * stride, px, y * stride, stride);
                    Buffer.BlockCopy(row, 0, px, (h - 1 - y) * stride, stride);
                }
            }
            var bmp = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgra32, null, px, w * 4);
            bmp.Freeze();
            return bmp;
        }
    }
}
