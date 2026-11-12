"""Make the single main.c required for submission (lec10 project guide p.8).

Output: firmware/submit/main.c
  = firmware/main.c
  + every file in firmware/App/ appended as // comments

Usage (from repo root):  python tools/merge_for_submit.py
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FW = ROOT / "firmware"
APP = FW / "App"
OUT_DIR = FW / "submit"

# Headers first, then sources, each sorted by name
ORDER = sorted(APP.glob("*.h")) + sorted(APP.glob("*.c"))


def read(p: Path) -> str:
    return p.read_text(encoding="utf-8-sig", errors="replace")


def main() -> None:
    parts = [read(FW / "main.c").rstrip(), ""]
    parts.append("// " + "=" * 70)
    parts.append("// Other source files (attached as comments for submission)")
    parts.append("// " + "=" * 70)
    for f in ORDER:
        parts.append("")
        parts.append(f"// ----- App/{f.name} " + "-" * 40)
        for line in read(f).splitlines():
            parts.append("// " + line)
    OUT_DIR.mkdir(exist_ok=True)
    out = OUT_DIR / "main.c"
    out.write_text("\n".join(parts) + "\n", encoding="utf-8-sig")
    print(f"wrote {out.relative_to(ROOT)} ({len(ORDER)} files attached)")


if __name__ == "__main__":
    main()
