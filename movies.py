"""Convert trusted local clips to the CS2 NX movie profile."""
from pathlib import Path
import subprocess, argparse, re, shutil

def convert(src,dst):
    if not re.fullmatch(r"[a-zA-Z0-9_-]{1,90}",src.stem):
        raise ValueError("Use the ASCII movie key from the script as the file name")
    dst.mkdir(parents=True,exist_ok=True)
    out=dst/(src.stem.lower()+".mpg")
    exe=Path(shutil.which("ffmpeg") or "ffmpeg")
    if exe.suffix.lower()==".cmd" and (exe.parent/"ffmpeg/ffmpeg.exe").is_file():
        exe=exe.parent/"ffmpeg/ffmpeg.exe"
    subprocess.run([str(exe),"-nostdin","-n","-i",str(src),"-map","0:v:0","-map","0:a:0?",
        "-vf","scale=480:360:force_original_aspect_ratio=decrease,pad=480:360:(ow-iw)/2:(oh-ih)/2,setsar=1",
        "-r","25","-c:v","mpeg1video","-pix_fmt","yuv420p","-bf","0","-b:v","2000k",
        "-c:a","mp2","-ar","44100","-ac","2","-b:a","192k","-f","mpeg",str(out)],check=True)
    return out

if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("directory",type=Path)
    cli.add_argument("clips",type=Path,nargs="+")
    args=cli.parse_args()
    for clip in args.clips:
        print(convert(clip,args.directory))
