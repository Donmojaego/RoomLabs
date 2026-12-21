Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

public static class SkinExtractor {
    static bool IsChromaGreen(byte r, byte g, byte b) {
        int maxRB = Math.Max(r, b);
        return ((g - maxRB) > 45 && g > 110);
    }

    public static void ExtractSheet(string srcPath, string outDir, int startIndex) {
        using (var src = new Bitmap(srcPath)) {
            int w = src.Width, h = src.Height;
            var rect = new Rectangle(0, 0, w, h);
            var bd = src.LockBits(rect, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            byte[] buf = new byte[Math.Abs(bd.Stride) * h];
            Marshal.Copy(bd.Scan0, buf, 0, buf.Length);
            int stride = bd.Stride;
            src.UnlockBits(bd);

            var bands = new List<int[]>();
            bool inBand = false;
            int yStart = 0;
            for (int y = 0; y < h; y++) {
                int nonGreen = 0;
                int row = y * stride;
                for (int x = 20; x < w - 20; x += 4) {
                    int p = row + x * 4;
                    if (!IsChromaGreen(buf[p+2], buf[p+1], buf[p])) nonGreen++;
                }
                if (nonGreen > 15 && !inBand) { inBand = true; yStart = y; }
                else if (nonGreen <= 15 && inBand) { inBand = false; bands.Add(new int[]{ yStart, y - 1 }); }
            }
            if (inBand) bands.Add(new int[]{ yStart, h - 1 });

            for (int i = 0; i < bands.Count; i++) {
                int y0 = bands[i][0], y1 = bands[i][1];
                int x0 = w, x1 = 0;
                for (int y = y0; y <= y1; y += 2) {
                    int row = y * stride;
                    for (int x = 0; x < w; x++) {
                        int p = row + x * 4;
                        if (!IsChromaGreen(buf[p+2], buf[p+1], buf[p])) {
                            if (x < x0) x0 = x;
                            if (x > x1) x1 = x;
                        }
                    }
                }
                int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
                byte[] dstBuf = new byte[bw * bh * 4];
                bool[] mask = new bool[bw * bh];
                bool[] visited = new bool[bw * bh];

                for (int py = 0; py < bh; py++) {
                    int sRow = (y0 + py) * stride;
                    int dRow = py * bw * 4;
                    for (int px = 0; px < bw; px++) {
                        int sp = sRow + (x0 + px) * 4;
                        int dp = dRow + px * 4;
                        byte b = buf[sp], g = buf[sp+1], r = buf[sp+2];
                        dstBuf[dp] = b; dstBuf[dp+1] = g; dstBuf[dp+2] = r; dstBuf[dp+3] = 255;
                        mask[py * bw + px] = IsChromaGreen(r, g, b);
                    }
                }

                var q = new Queue<int>();
                Action<int, int> pushSeed = (sx, sy) => {
                    if (sx >= 0 && sx < bw && sy >= 0 && sy < bh) {
                        int idx = sy * bw + sx;
                        if (mask[idx] && !visited[idx]) { visited[idx] = true; q.Enqueue(idx); }
                    }
                };

                for (int px = 0; px < bw; px++) { pushSeed(px, 0); pushSeed(px, 1); pushSeed(px, bh - 2); pushSeed(px, bh - 1); }
                for (int py = 0; py < bh; py++) { pushSeed(0, py); pushSeed(1, py); pushSeed(bw - 2, py); pushSeed(bw - 1, py); }
                for (int rx = 10; rx <= 22; rx += 3) {
                    for (int ry = 10; ry <= 22; ry += 3) {
                        pushSeed(rx, ry);
                        pushSeed(bw - 1 - rx, ry);
                        pushSeed(rx, bh - 1 - ry);
                        pushSeed(bw - 1 - rx, bh - 1 - ry);
                    }
                }
                for (int fx = (int)(bw * 0.42); fx <= (int)(bw * 0.56); fx += 6) pushSeed(fx, bh / 2);

                while (q.Count > 0) {
                    int idx = q.Dequeue();
                    int px = idx % bw, py = idx / bw;
                    int dp = idx * 4;
                    dstBuf[dp] = dstBuf[dp+1] = dstBuf[dp+2] = dstBuf[dp+3] = 0;
                    if (px > 0 && mask[idx-1] && !visited[idx-1]) { visited[idx-1] = true; q.Enqueue(idx-1); }
                    if (px + 1 < bw && mask[idx+1] && !visited[idx+1]) { visited[idx+1] = true; q.Enqueue(idx+1); }
                    if (py > 0 && mask[idx-bw] && !visited[idx-bw]) { visited[idx-bw] = true; q.Enqueue(idx-bw); }
                    if (py + 1 < bh && mask[idx+bw] && !visited[idx+bw]) { visited[idx+bw] = true; q.Enqueue(idx+bw); }
                }

                // Décontamination verte sur bordures immédiates
                for (int py = 1; py < bh - 1; py++) {
                    for (int px = 1; px < bw - 1; px++) {
                        int idx = py * bw + px;
                        if (!visited[idx] && (visited[idx-1] || visited[idx+1] || visited[idx-bw] || visited[idx+bw])) {
                            int dp = idx * 4;
                            byte b = dstBuf[dp], g = dstBuf[dp+1], r = dstBuf[dp+2];
                            int maxRB = Math.Max(r, b);
                            int ge = g - maxRB;
                            if (ge > 12) {
                                dstBuf[dp+1] = (byte)Math.Min((int)g, maxRB + 4);
                                dstBuf[dp+3] = (byte)Math.Max(40, 255 - ge * 3);
                            }
                        }
                    }
                }

                using (var dst = new Bitmap(bw, bh, PixelFormat.Format32bppArgb)) {
                    var dbd = dst.LockBits(new Rectangle(0, 0, bw, bh), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
                    Marshal.Copy(dstBuf, 0, dbd.Scan0, dstBuf.Length);
                    dst.UnlockBits(dbd);
                    string outPath = Path.Combine(outDir, string.Format("skin_{0:D2}.png", startIndex + i));
                    dst.Save(outPath, ImageFormat.Png);
                    Console.WriteLine("Exported " + outPath + " (" + bw + "x" + bh + ")");
                }
            }
        }
    }

    public static void CropSave(string srcPath, int x, int y, int w, int h, string outPath) {
        using (var src = new Bitmap(srcPath))
        using (var dst = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(dst)) {
            g.DrawImage(src, new Rectangle(0, 0, w, h), new Rectangle(x, y, w, h), GraphicsUnit.Pixel);
            dst.Save(outPath, ImageFormat.Png);
        }
    }
}
"@

$srcDir = "C:\Users\compa\.gemini\antigravity\brain\fa10abbc-fa35-423d-bfb0-c9131bd0f8e3\.user_uploaded"
$outDir = "C:\Users\compa\.gemini\antigravity\scratch\TheHolyRack\assets\skins"
$hwDir  = "C:\Users\compa\.gemini\antigravity\scratch\TheHolyRack\assets\hardware"
New-Item -ItemType Directory -Force -Path $outDir, $hwDir | Out-Null

[SkinExtractor]::ExtractSheet((Join-Path $srcDir "media_1797347811816_7683578d.jpg"), $outDir, 1)
[SkinExtractor]::ExtractSheet((Join-Path $srcDir "media_1797347811926_8a4bf083.jpg"), $outDir, 11)
[SkinExtractor]::CropSave((Join-Path $srcDir "media_1797347811865_f56e44a3.jpg"), 520, 158, 474, 44, (Join-Path $hwDir "top_bezel_ref.png"))
[SkinExtractor]::CropSave((Join-Path $srcDir "media_1797347811865_f56e44a3.jpg"), 28, 158, 474, 36, (Join-Path $hwDir "blank_slot.png"))
[SkinExtractor]::CropSave((Join-Path $srcDir "media_1797347811865_f56e44a3.jpg"), 520, 207, 474, 34, (Join-Path $hwDir "bottom_grille.png"))
[SkinExtractor]::CropSave((Join-Path $srcDir "media_1797347811865_f56e44a3.jpg"), 28, 295, 474, 242, (Join-Path $hwDir "expanded_frame.png"))
Write-Host "Extraction terminée."
