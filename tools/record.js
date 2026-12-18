/* 페이지를 프레임 단위로 녹화해 MP4로 만든다.
 *
 *   node tools/record.js                       전체 (162초)
 *   node tools/record.js --from 0 --to 5       앞 5초만 (확인용)
 *   node tools/record.js --out out/demo.mp4
 *
 * 실시간 캡처가 아니라 seek(i/fps) → 스크린샷을 반복한다.
 * 느려도 끊긴 프레임이 안 생기고, 몇 번을 돌려도 같은 영상이 나온다.
 */
"use strict";
const { spawn, spawnSync } = require("child_process");
const fs = require("fs");
const path = require("path");
const { launch, pageUrl } = require("./cdp");

function arg(name, def) {
  const i = process.argv.indexOf("--" + name);
  return i === -1 ? def : process.argv[i + 1];
}
const FPS = Number(arg("fps", 30));
const OUT = path.resolve(__dirname, "..", arg("out", "out/demo.mp4"));

// ffmpeg 찾기: FFMPEG 환경변수 → pip 의 imageio-ffmpeg → PATH
function findFfmpeg() {
  if (process.env.FFMPEG) return process.env.FFMPEG;
  // shell 을 쓰면 -c 뒤 코드가 공백에서 쪼개지므로 그대로 넘긴다.
  // -X utf8 이 없으면 경로에 한글이 있을 때 콘솔 코드페이지로 나와 깨진다
  // (-I 는 환경변수를 무시하므로 PYTHONIOENCODING 으로는 안 된다).
  for (const py of ["python", "python3", "py"]) {
    const r = spawnSync(py, ["-I", "-X", "utf8", "-c",
      "import imageio_ffmpeg;print(imageio_ffmpeg.get_ffmpeg_exe())"], { encoding: "utf8" });
    const got = (r.stdout || "").trim();
    if (got && fs.existsSync(got)) return got;
  }
  return "ffmpeg";   // PATH 에 있기를 기대
}

(async () => {
  const cdp = await launch(pageUrl("video/index.html"), { port: Number(arg("port", 9343)) });
  await cdp.ready();
  const duration = await cdp.evaluate("window.DURATION");
  const from = Number(arg("from", 0));
  const to = Math.min(Number(arg("to", duration)), duration);
  const total = Math.round((to - from) * FPS);

  fs.mkdirSync(path.dirname(OUT), { recursive: true });
  const ff = spawn(findFfmpeg(), [
    "-y", "-f", "image2pipe", "-framerate", String(FPS), "-i", "-",
    "-c:v", "libx264", "-crf", "16", "-preset", "medium",
    "-pix_fmt", "yuv420p",            // 어느 재생기에서나 열리도록
    "-movflags", "+faststart", OUT,
  ], { stdio: ["pipe", "ignore", "pipe"] });

  ff.on("error", e => { console.error("\nffmpeg 실행 실패: " + e.message
    + "\nFFMPEG 환경변수로 실행 파일 경로를 직접 줄 수 있다."); process.exit(1); });
  let ffErr = "";
  ff.stderr.on("data", d => { ffErr += d; if (ffErr.length > 8000) ffErr = ffErr.slice(-8000); });
  const done = new Promise((res, rej) =>
    ff.on("close", c => c === 0 ? res() : rej(new Error("ffmpeg 종료 코드 " + c + "\n" + ffErr.slice(-1500)))));
  ff.stdin.on("error", () => { /* ffmpeg 가 먼저 죽으면 close 에서 처리 */ });

  const t0 = Date.now();
  for (let i = 0; i < total; i++) {
    await cdp.evaluate(`window.seek(${(from + i / FPS).toFixed(6)})`);
    const png = await cdp.screenshot();
    if (!ff.stdin.write(png)) await new Promise(r => ff.stdin.once("drain", r));
    if (i % (FPS * 5) === 0 || i === total - 1) {
      const sec = (Date.now() - t0) / 1000;
      const pct = ((i + 1) / total * 100).toFixed(1);
      const eta = i ? ((sec / (i + 1)) * (total - i - 1)).toFixed(0) : "?";
      process.stdout.write(`\r  ${pct}%  ${i + 1}/${total} 프레임  경과 ${sec.toFixed(0)}초  남은 약 ${eta}초   `);
    }
  }
  ff.stdin.end();
  cdp.close();
  await done;
  const mb = (fs.statSync(OUT).size / 1048576).toFixed(1);
  console.log(`\n완료: ${OUT}  ${mb}MB  ${(total / FPS).toFixed(2)}초  ${FPS}fps`);
})().catch(e => { console.error("\n녹화 실패: " + e.message); process.exit(1); });
