using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Security.Cryptography;

// Single-file, embedded-data VPK v2. Only the small release payloads are supported.
public static class ReleaseVpk
{
    private const uint Signature = 0x55aa1234;
    private const ushort Embedded = 0x7fff;

    private static void WriteString(BinaryWriter writer, string text)
    {
        writer.Write(Encoding.ASCII.GetBytes(text));
        writer.Write((byte)0);
    }

    private static string ReadString(BinaryReader reader)
    {
        var result = new StringBuilder();
        byte value;
        while ((value = reader.ReadByte()) != 0) result.Append((char)value);
        return result.ToString();
    }

    private static uint Crc32(byte[] bytes)
    {
        uint crc = uint.MaxValue;
        foreach (byte value in bytes)
        {
            crc ^= value;
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc & 1) != 0 ? (crc >> 1) ^ 0xedb88320u : crc >> 1;
        }
        return ~crc;
    }

    public static void Pack(string output, Dictionary<string, byte[]> files)
    {
        if (files.Count == 0) throw new ArgumentException("Empty VPK payload.");
        var entries = files.OrderBy(f => f.Key, StringComparer.Ordinal).Select(f =>
        {
            int slash = f.Key.LastIndexOf('/');
            string folder = slash < 0 ? " " : f.Key.Substring(0, slash);
            string filename = f.Key.Substring(slash + 1);
            string extension = Path.GetExtension(filename).TrimStart('.');
            if (extension.Length == 0 || f.Key.Any(c => c <= ' ' || c > '~' || c == '\\') ||
                f.Key.Split('/').Any(part => part == "" || part == "." || part == ".."))
                throw new ArgumentException("Unsupported VPK path: " + f.Key);
            return new { Folder = folder, Extension = extension, Name = Path.GetFileNameWithoutExtension(filename), Data = f.Value };
        });

        using (var tree = new MemoryStream())
        using (var data = new MemoryStream())
        using (var writer = new BinaryWriter(tree))
        using (var outputStream = new MemoryStream())
        using (var archive = new BinaryWriter(outputStream))
        using (var md5 = MD5.Create())
        {
            foreach (var extension in entries.GroupBy(e => e.Extension))
            {
                WriteString(writer, extension.Key);
                foreach (var folder in extension.GroupBy(e => e.Folder))
                {
                    WriteString(writer, folder.Key);
                    foreach (var file in folder)
                    {
                        WriteString(writer, file.Name);
                        writer.Write(Crc32(file.Data));
                        writer.Write((ushort)0);  // no preload data
                        writer.Write(Embedded);
                        writer.Write(checked((uint)data.Length));
                        writer.Write(checked((uint)file.Data.Length));
                        writer.Write(ushort.MaxValue);
                        data.Write(file.Data, 0, file.Data.Length);
                    }
                    WriteString(writer, "");
                }
                WriteString(writer, "");
            }
            WriteString(writer, "");
            byte[] index = tree.ToArray();
            archive.Write(Signature);
            archive.Write(2u);
            archive.Write((uint)index.Length);
            archive.Write(checked((uint)data.Length));
            archive.Write(0u);  // no external archive MD5 entries
            archive.Write(48u); // three MD5 digests in the footer
            archive.Write(0u);  // no signature section
            archive.Write(index);
            archive.Write(data.ToArray());
            archive.Write(md5.ComputeHash(index));
            archive.Write(md5.ComputeHash(Array.Empty<byte>()));
            archive.Write(md5.ComputeHash(outputStream.ToArray()));
            File.WriteAllBytes(output, outputStream.ToArray());
        }
    }

    public static void Verify(string output, Dictionary<string, byte[]> expected)
    {
        byte[] bytes = File.ReadAllBytes(output);
        using (var stream = new MemoryStream(bytes))
        using (var reader = new BinaryReader(stream))
        using (var md5 = MD5.Create())
        {
            if (reader.ReadUInt32() != Signature || reader.ReadUInt32() != 2u) throw new InvalidDataException("Invalid VPK header.");
            int treeSize = reader.ReadInt32(), dataSize = reader.ReadInt32();
            int dataStart = checked(28 + treeSize), footer = checked(dataStart + dataSize);
            if (reader.ReadUInt32() != 0u || reader.ReadUInt32() != 48u || reader.ReadUInt32() != 0u ||
                treeSize <= 0 || dataSize < 0 || bytes.Length != checked(footer + 48))
                throw new InvalidDataException("Invalid VPK layout.");
            if (!md5.ComputeHash(bytes, 28, treeSize).SequenceEqual(bytes.Skip(footer).Take(16)) ||
                !md5.ComputeHash(Array.Empty<byte>()).SequenceEqual(bytes.Skip(footer + 16).Take(16)) ||
                !md5.ComputeHash(bytes, 0, footer + 32).SequenceEqual(bytes.Skip(footer + 32)))
                throw new InvalidDataException("Invalid VPK footer.");

            var seen = new HashSet<string>(StringComparer.Ordinal);
            for (string ext; (ext = ReadString(reader)) != "";)
            for (string dir; (dir = ReadString(reader)) != "";)
            for (string name; (name = ReadString(reader)) != "";)
            {
                string path = (dir == " " ? "" : dir + "/") + name + "." + ext;
                uint checksum = reader.ReadUInt32();
                if (reader.ReadUInt16() != 0 || reader.ReadUInt16() != Embedded) throw new InvalidDataException("Unsupported VPK entry.");
                int offset = reader.ReadInt32(), length = reader.ReadInt32();
                if (reader.ReadUInt16() != ushort.MaxValue || offset < 0 || length < 0 || offset > dataSize - length ||
                    !seen.Add(path) || !expected.TryGetValue(path, out byte[] content) || length != content.Length ||
                    checksum != Crc32(content) || !bytes.Skip(dataStart + offset).Take(length).SequenceEqual(content))
                    throw new InvalidDataException("VPK entry differs: " + path);
            }
            if (stream.Position != dataStart || seen.Count != expected.Count) throw new InvalidDataException("Incomplete VPK index.");
        }
    }
}
