// Losa OS build tools: ustar tar writer + ISO9660/El Torito (BIOS, no-emulation) image writer.
// Written for C# 5 so it compiles with Windows PowerShell 5.1's Add-Type as well as PowerShell 7.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Losa
{
    public class BuildFile
    {
        public string Path;   // forward slashes, no leading slash, e.g. "boot/limine/limine.conf"
        public byte[] Data;   // null => empty directory
        public BuildFile(string path, byte[] data) { Path = path; Data = data; }
    }

    public static class TarWriter
    {
        static void Put(byte[] b, int off, string s)
        {
            byte[] a = Encoding.ASCII.GetBytes(s);
            Array.Copy(a, 0, b, off, a.Length);
        }
        static void Octal(byte[] b, int off, int width, long v)
        {
            string s = Convert.ToString(v, 8).PadLeft(width - 1, '0');
            Put(b, off, s);
            b[off + width - 1] = 0;
        }
        public static byte[] Build(List<BuildFile> files)
        {
            MemoryStream ms = new MemoryStream();
            foreach (BuildFile f in files)
            {
                bool dir = f.Data == null;
                string name = f.Path.Replace('\\', '/');
                if (dir && !name.EndsWith("/")) name += "/";
                string prefix = "";
                if (name.Length > 100)
                {
                    int cut = name.LastIndexOf('/', Math.Min(name.Length - 2, 155));
                    if (cut < 0 || name.Length - cut - 1 > 100) throw new Exception("tar path too long: " + name);
                    prefix = name.Substring(0, cut); name = name.Substring(cut + 1);
                }
                byte[] h = new byte[512];
                Put(h, 0, name);
                Put(h, 100, dir ? "0000755" : "0000644");
                Put(h, 108, "0000000"); Put(h, 116, "0000000");
                Octal(h, 124, 12, dir ? 0 : f.Data.Length);
                Octal(h, 136, 12, 0);
                for (int i = 148; i < 156; i++) h[i] = 0x20;
                h[156] = (byte)(dir ? '5' : '0');
                Put(h, 257, "ustar"); h[262] = 0; Put(h, 263, "00");
                if (prefix.Length > 0) Put(h, 345, prefix);
                long sum = 0; for (int i = 0; i < 512; i++) sum += h[i];
                Put(h, 148, Convert.ToString(sum, 8).PadLeft(6, '0')); h[154] = 0; h[155] = 0x20;
                ms.Write(h, 0, 512);
                if (!dir && f.Data.Length > 0)
                {
                    ms.Write(f.Data, 0, f.Data.Length);
                    int pad = (512 - f.Data.Length % 512) % 512;
                    ms.Write(new byte[pad], 0, pad);
                }
            }
            ms.Write(new byte[1024], 0, 1024);
            return ms.ToArray();
        }
    }

    public static class IsoWriter
    {
        const int SS = 2048;

        class DirNode
        {
            public string Name; public DirNode Parent;
            public List<DirNode> Dirs = new List<DirNode>();
            public List<FileNode> Files = new List<FileNode>();
            public uint Lba, Size; public int Num;
        }
        class FileNode { public string Name; public byte[] Data; public uint Lba; public string Path; }

        static void LE16(byte[] b, int o, int v) { b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); }
        static void BE16(byte[] b, int o, int v) { b[o] = (byte)(v >> 8); b[o + 1] = (byte)v; }
        static void LE32(byte[] b, int o, uint v) { b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); b[o + 2] = (byte)(v >> 16); b[o + 3] = (byte)(v >> 24); }
        static void BE32(byte[] b, int o, uint v) { b[o] = (byte)(v >> 24); b[o + 1] = (byte)(v >> 16); b[o + 2] = (byte)(v >> 8); b[o + 3] = (byte)v; }
        static void Both32(byte[] b, int o, uint v) { LE32(b, o, v); BE32(b, o + 4, v); }
        static void Both16(byte[] b, int o, int v) { LE16(b, o, v); BE16(b, o + 2, v); }
        static void Str(byte[] b, int o, int len, string s)
        {
            for (int i = 0; i < len; i++) b[o + i] = (byte)(i < s.Length ? s[i] : ' ');
        }

        static DirNode Child(DirNode d, string name)
        {
            foreach (DirNode c in d.Dirs) if (c.Name == name) return c;
            DirNode n = new DirNode(); n.Name = name; n.Parent = d; d.Dirs.Add(n); return n;
        }

        static int RecLen(string name) { int l = 33 + name.Length; return (l & 1) == 1 ? l + 1 : l; }

        static void DateRec(byte[] b, int o, DateTime t)
        {
            b[o] = (byte)(t.Year - 1900); b[o + 1] = (byte)t.Month; b[o + 2] = (byte)t.Day;
            b[o + 3] = (byte)t.Hour; b[o + 4] = (byte)t.Minute; b[o + 5] = (byte)t.Second; b[o + 6] = 0;
        }
        static int DirRec(byte[] b, int o, uint lba, uint size, bool dir, byte[] id, DateTime t)
        {
            int len = 33 + id.Length; if ((len & 1) == 1) len++;
            b[o] = (byte)len; b[o + 1] = 0;
            Both32(b, o + 2, lba); Both32(b, o + 10, size);
            DateRec(b, o + 18, t);
            b[o + 25] = (byte)(dir ? 2 : 0); b[o + 26] = 0; b[o + 27] = 0;
            Both16(b, o + 28, 1);
            b[o + 32] = (byte)id.Length;
            Array.Copy(id, 0, b, o + 33, id.Length);
            return len;
        }
        static string VolDate(DateTime t) { return t.ToString("yyyyMMddHHmmss") + "00"; }

        static uint DirSize(DirNode d)
        {
            int off = 68, sectors = 1;   // "." and ".." live in sector 0
            List<string> names = new List<string>();
            foreach (DirNode c in d.Dirs) names.Add(c.Name);
            foreach (FileNode f in d.Files) names.Add(f.Name);
            foreach (string n in names)
            {
                int l = RecLen(n);
                if (off + l > SS) { sectors++; off = 0; }
                off += l;
            }
            return (uint)(sectors * SS);
        }

        public static void Build(string outFile, string volumeId, List<BuildFile> files, string bootImagePath)
        {
            DateTime now = DateTime.UtcNow;
            DirNode root = new DirNode(); root.Name = ""; root.Parent = null;
            FileNode boot = null;
            foreach (BuildFile bf in files)
            {
                string[] parts = bf.Path.Replace('\\', '/').Trim('/').Split('/');
                DirNode d = root;
                for (int i = 0; i < parts.Length - 1; i++) d = Child(d, parts[i]);
                if (bf.Data == null) { Child(d, parts[parts.Length - 1]); continue; }
                FileNode fn = new FileNode(); fn.Name = parts[parts.Length - 1]; fn.Data = bf.Data; fn.Path = string.Join("/", parts);
                d.Files.Add(fn);
                if (fn.Path == bootImagePath) boot = fn;
            }
            if (boot == null) throw new Exception("boot image not found in file list: " + bootImagePath);

            // BFS ordering = path table order
            List<DirNode> order = new List<DirNode>(); order.Add(root);
            for (int i = 0; i < order.Count; i++)
            {
                order[i].Dirs.Sort(delegate (DirNode a, DirNode b) { return string.CompareOrdinal(a.Name, b.Name); });
                order[i].Files.Sort(delegate (FileNode a, FileNode b) { return string.CompareOrdinal(a.Name, b.Name); });
                order[i].Num = i + 1;
                order.AddRange(order[i].Dirs);
            }

            // path table size
            int ptSize = 0;
            foreach (DirNode d in order) { int idl = d == root ? 1 : d.Name.Length; ptSize += 8 + idl + (idl & 1); }
            uint ptSectors = (uint)((ptSize + SS - 1) / SS);

            uint lba = 20;
            uint ptL = lba; lba += ptSectors;
            uint ptM = lba; lba += ptSectors;
            foreach (DirNode d in order) { d.Size = DirSize(d); d.Lba = lba; lba += d.Size / SS; }
            List<FileNode> allFiles = new List<FileNode>();
            foreach (DirNode d in order) allFiles.AddRange(d.Files);
            foreach (FileNode f in allFiles) { f.Lba = lba; lba += (uint)((f.Data.Length + SS - 1) / SS); }
            uint total = lba;

            byte[] img = new byte[(long)total * SS];

            // ---- Primary Volume Descriptor (sector 16) ----
            int p = 16 * SS;
            img[p] = 1; Str(img, p + 1, 5, "CD001"); img[p + 6] = 1;
            Str(img, p + 8, 32, ""); Str(img, p + 40, 32, volumeId.ToUpperInvariant());
            Both32(img, p + 80, total);
            Both16(img, p + 120, 1); Both16(img, p + 124, 1); Both16(img, p + 128, SS);
            Both32(img, p + 132, (uint)ptSize);
            LE32(img, p + 140, ptL); BE32(img, p + 148, ptM);
            DirRec(img, p + 156, root.Lba, root.Size, true, new byte[] { 0 }, now);
            Str(img, p + 190, 128, ""); Str(img, p + 318, 128, "LOSA OS BUILD TOOLS");
            Str(img, p + 446, 128, ""); Str(img, p + 574, 128, "LOSA OS");
            Str(img, p + 702, 37, ""); Str(img, p + 739, 37, ""); Str(img, p + 776, 37, "");
            Str(img, p + 813, 16, VolDate(now)); Str(img, p + 830, 16, VolDate(now));
            Str(img, p + 847, 16, "0000000000000000"); Str(img, p + 864, 16, VolDate(now));
            img[p + 881] = 1;

            // ---- El Torito Boot Record (sector 17) ----
            p = 17 * SS;
            img[p] = 0; Str(img, p + 1, 5, "CD001"); img[p + 6] = 1;
            Str(img, p + 7, 32, "EL TORITO SPECIFICATION");
            for (int i = 0; i < 23; i++) { }
            // spec: identifier is zero padded, not space padded
            for (int i = 7 + 23; i < 7 + 32; i++) img[p + i] = 0;
            LE32(img, p + 71, 19);

            // ---- Terminator (sector 18) ----
            p = 18 * SS; img[p] = 255; Str(img, p + 1, 5, "CD001"); img[p + 6] = 1;

            // ---- Boot catalog (sector 19) ----
            p = 19 * SS;
            img[p] = 1; img[p + 1] = 0;
            Str(img, p + 4, 24, "LOSA OS");
            for (int i = 4 + 7; i < 28; i++) img[p + i] = 0;
            img[p + 30] = 0x55; img[p + 31] = 0xAA;
            int csum = 0; for (int i = 0; i < 32; i += 2) csum += img[p + i] | (img[p + i + 1] << 8);
            int fix = (0x10000 - (csum & 0xFFFF)) & 0xFFFF; img[p + 28] = (byte)fix; img[p + 29] = (byte)(fix >> 8);
            img[p + 32] = 0x88; img[p + 33] = 0; LE16(img, p + 38, 4); LE32(img, p + 40, boot.Lba);

            // ---- boot info table inside the boot image (offset 8) ----
            byte[] bi = (byte[])boot.Data.Clone();
            LE32(bi, 8, 16); LE32(bi, 12, boot.Lba); LE32(bi, 16, (uint)bi.Length);
            uint cs = 0; for (int i = 64; i + 3 < bi.Length; i += 4) cs += (uint)(bi[i] | (bi[i + 1] << 8) | (bi[i + 2] << 16) | (bi[i + 3] << 24));
            LE32(bi, 20, cs);
            for (int i = 24; i < 64; i++) bi[i] = 0;
            boot.Data = bi;

            // ---- path tables ----
            foreach (int pass in new int[] { 0, 1 })
            {
                int o = (int)(pass == 0 ? ptL : ptM) * SS;
                foreach (DirNode d in order)
                {
                    byte[] id = d == root ? new byte[] { 0 } : Encoding.ASCII.GetBytes(d.Name);
                    img[o] = (byte)id.Length; img[o + 1] = 0;
                    int parent = d == root ? 1 : d.Parent.Num;
                    if (pass == 0) { LE32(img, o + 2, d.Lba); LE16(img, o + 6, parent); } else { BE32(img, o + 2, d.Lba); BE16(img, o + 6, parent); }
                    Array.Copy(id, 0, img, o + 8, id.Length);
                    o += 8 + id.Length + (id.Length & 1);
                }
            }

            // ---- directories ----
            foreach (DirNode d in order)
            {
                int baseOff = (int)d.Lba * SS, off = 0;
                off += DirRec(img, baseOff + off, d.Lba, d.Size, true, new byte[] { 0 }, now);
                DirNode par = d.Parent == null ? d : d.Parent;
                off += DirRec(img, baseOff + off, par.Lba, par.Size, true, new byte[] { 1 }, now);
                List<object> kids = new List<object>();
                foreach (DirNode c in d.Dirs) kids.Add(c);
                foreach (FileNode f in d.Files) kids.Add(f);
                kids.Sort(delegate (object a, object b)
                {
                    string na = a is DirNode ? ((DirNode)a).Name : ((FileNode)a).Name;
                    string nb = b is DirNode ? ((DirNode)b).Name : ((FileNode)b).Name;
                    return string.CompareOrdinal(na, nb);
                });
                foreach (object k in kids)
                {
                    bool isDir = k is DirNode;
                    string nm = isDir ? ((DirNode)k).Name : ((FileNode)k).Name;
                    int l = RecLen(nm);
                    if ((off % SS) + l > SS) off = ((off / SS) + 1) * SS;
                    byte[] id = Encoding.ASCII.GetBytes(nm);
                    if (isDir) DirRec(img, baseOff + off, ((DirNode)k).Lba, ((DirNode)k).Size, true, id, now);
                    else DirRec(img, baseOff + off, ((FileNode)k).Lba, (uint)((FileNode)k).Data.Length, false, id, now);
                    off += l;
                }
            }

            // ---- file data ----
            foreach (FileNode f in allFiles) Array.Copy(f.Data, 0, img, (long)f.Lba * SS, f.Data.Length);

            File.WriteAllBytes(outFile, img);
        }
    }
}
