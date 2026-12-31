#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow"]
# ///
"""Generate deterministic, benign historical SunChan upload fixtures."""

from __future__ import annotations

import hashlib
import io
import os
import random
from datetime import UTC, datetime, timedelta
from pathlib import Path

from PIL import Image, ImageDraw


CHALLENGE_DIR = Path(__file__).resolve().parent.parent
UPLOAD_DIR = CHALLENGE_DIR / "rootfs-overlay/srv/sunchan/uploads/po"
THUMB_DIR = CHALLENGE_DIR / "rootfs-overlay/srv/sunchan/thumbs/po"
MANIFEST = CHALLENGE_DIR / "author/historical-uploads.tsv"
UPLOAD_LOG = CHALLENGE_DIR / "rootfs-overlay/var/log/sunchan/uploads.log"
THUMB_LOG = CHALLENGE_DIR / "rootfs-overlay/var/log/sunchan/thumbnail.log"
NGINX_LOG = CHALLENGE_DIR / "rootfs-overlay/var/log/nginx/access.log"
TARGET_NAME = "184726.pdf"
TARGET_SHA256 = "68404e7b144d7f335f6023bfb439fcbc77479ebb65ecff1f742490172930f09b"

BASE_IDS = [179900 + 92 * index for index in range(48)]
RECENT_IDS = [184681, 184719, 184724, 184735, 184752, 184772]
BASE_FORMATS = ["pdf", "png", "jpg", "gif", "webp", "pdf"] * 8
RECENT_FORMATS = ["pdf", "png", "pdf", "jpg", "gif", "webp"]
RECENT_TIMES = [
    "2026-08-14T18:11:05Z",
    "2026-08-14T18:34:48Z",
    "2026-08-14T18:39:26Z",
    "2026-08-14T18:48:53Z",
    "2026-08-14T19:06:17Z",
    "2026-08-14T19:31:42Z",
]
TITLES = [
    "Desk crane draft",
    "Small lighthouse pattern",
    "Modular cube notes",
    "Lucky star strip guide",
    "Folded tray revision",
    "Paper bus side panel",
    "Tiny house roof study",
    "Envelope practice sheet",
    "Flower unit reference",
]


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def palette(post_id: int) -> tuple[tuple[int, int, int], ...]:
    rng = random.Random(post_id)
    return tuple((rng.randrange(80, 220), rng.randrange(80, 220), rng.randrange(80, 220)) for _ in range(4))


def artwork(post_id: int, title: str, size: tuple[int, int] = (480, 360)) -> Image.Image:
    colors = palette(post_id)
    image = Image.new("RGB", size, (238, 232, 216))
    draw = ImageDraw.Draw(image)
    width, height = size
    for x in range(0, width, 24):
        draw.line((x, 0, x, height), fill=(218, 211, 194), width=1)
    for y in range(0, height, 24):
        draw.line((0, y, width, y), fill=(218, 211, 194), width=1)
    points = [(width // 2, 48), (width - 72, height // 2), (width // 2, height - 52), (72, height // 2)]
    draw.polygon(points, fill=colors[0], outline=(105, 83, 69))
    draw.polygon((points[0], points[1], (width // 2, height // 2)), fill=colors[1])
    draw.polygon((points[1], points[2], (width // 2, height // 2)), fill=colors[2])
    draw.polygon((points[2], points[3], (width // 2, height // 2)), fill=colors[3])
    draw.text((18, 16), f"ARCHIVE {post_id}", fill=(100, 55, 45))
    draw.text((18, height - 28), title, fill=(100, 55, 45))
    return image


def pdf_bytes(post_id: int, title: str) -> bytes:
    safe_title = title.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
    stream = (
        "BT /F1 18 Tf 54 740 Td (SunChan /po/ archive) Tj ET\n"
        f"BT /F1 12 Tf 54 712 Td ({safe_title}) Tj ET\n"
        f"BT /F1 9 Tf 54 692 Td (Historical upload {post_id}) Tj ET\n"
        "0.6 w 72 520 m 198 646 l 324 520 l 198 394 l h S\n"
        "[4 4] 0 d 72 520 m 324 520 l S 198 394 m 198 646 l S\n"
        "[] 0 d BT /F1 10 Tf 54 80 Td (Benign archived folding reference.) Tj ET\n"
    ).encode("ascii")
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 420 792] /Resources << /Font << /F1 5 0 R >> >> /Contents 4 0 R >>",
        b"<< /Length %d >>\nstream\n" % len(stream) + stream + b"endstream",
        b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
    ]
    output = io.BytesIO()
    output.write(b"%PDF-1.4\n")
    offsets = [0]
    for number, obj in enumerate(objects, start=1):
        offsets.append(output.tell())
        output.write(f"{number} 0 obj\n".encode("ascii"))
        output.write(obj + b"\nendobj\n")
    xref = output.tell()
    output.write(f"xref\n0 {len(objects) + 1}\n".encode("ascii"))
    output.write(b"0000000000 65535 f \n")
    for offset in offsets[1:]:
        output.write(f"{offset:010d} 00000 n \n".encode("ascii"))
    output.write(
        f"trailer\n<< /Size {len(objects) + 1} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n".encode("ascii")
    )
    return output.getvalue()


def save_upload(path: Path, extension: str, post_id: int, title: str) -> None:
    if extension == "pdf":
        path.write_bytes(pdf_bytes(post_id, title))
        return
    image = artwork(post_id, title)
    options: dict[str, object] = {}
    if extension == "jpg":
        options = {"quality": 82, "optimize": False, "progressive": False}
    elif extension == "gif":
        image = image.convert("P", palette=Image.Palette.ADAPTIVE, colors=64)
    elif extension == "webp":
        options = {"quality": 78, "method": 4}
    image.save(path, format={"jpg": "JPEG"}.get(extension, extension.upper()), **options)


def save_thumbnail(path: Path, post_id: int, title: str) -> None:
    image = artwork(post_id, title, (160, 120))
    image.save(path, format="PNG", optimize=False)


def iso_timestamp(index: int) -> str:
    return (datetime(2026, 6, 16, 8, 0, tzinfo=UTC) + timedelta(hours=29 * index)).strftime("%Y-%m-%dT%H:%M:%SZ")


def main() -> None:
    UPLOAD_DIR.mkdir(parents=True, exist_ok=True)
    THUMB_DIR.mkdir(parents=True, exist_ok=True)
    target = UPLOAD_DIR / TARGET_NAME
    if not target.exists() or sha256(target) != TARGET_SHA256:
        raise SystemExit("Target upload changed; refusing to regenerate history")
    for path in UPLOAD_DIR.iterdir():
        if path.is_file() and path.name != TARGET_NAME:
            path.unlink()
    for path in THUMB_DIR.iterdir():
        if path.is_file():
            path.unlink()

    records: list[dict[str, str]] = []
    entries = list(zip(BASE_IDS, BASE_FORMATS, [iso_timestamp(i) for i in range(48)], strict=True))
    entries += list(zip(RECENT_IDS, RECENT_FORMATS, RECENT_TIMES, strict=True))
    for index, (post_id, extension, timestamp) in enumerate(entries):
        filename = f"{post_id}.{extension}"
        title = TITLES[index % len(TITLES)]
        upload = UPLOAD_DIR / filename
        thumbnail = THUMB_DIR / f"{post_id}s.png"
        save_upload(upload, extension, post_id, title)
        save_thumbnail(thumbnail, post_id, title)
        epoch = datetime.fromisoformat(timestamp.replace("Z", "+00:00")).timestamp()
        os.utime(upload, (epoch, epoch))
        os.utime(thumbnail, (epoch, epoch))
        records.append(
            {
                "filename": filename,
                "type": {
                    "pdf": "application/pdf",
                    "png": "image/png",
                    "jpg": "image/jpeg",
                    "gif": "image/gif",
                    "webp": "image/webp",
                }[extension],
                "size": str(upload.stat().st_size),
                "sha256": sha256(upload),
                "timestamp": timestamp,
                "thumb_path": f"/srv/sunchan/thumbs/po/{thumbnail.name}",
            }
        )

    target_timestamp = "2026-08-14T18:42:11Z"
    records.append(
        {
            "filename": TARGET_NAME,
            "type": "application/postscript",
            "size": str(target.stat().st_size),
            "sha256": sha256(target),
            "timestamp": target_timestamp,
            "thumb_path": "",
        }
    )
    records.sort(key=lambda row: row["timestamp"])
    header = ["filename", "type", "size", "sha256", "timestamp", "thumb_path"]
    MANIFEST.write_text(
        "\t".join(header) + "\n" + "".join("\t".join(row[column] for column in header) + "\n" for row in records),
        encoding="utf-8",
    )

    target_upload_lines = [line for line in UPLOAD_LOG.read_text(encoding="utf-8").splitlines() if "184726" in line or "u-7f31" in line]
    target_thumb_lines = [line for line in THUMB_LOG.read_text(encoding="utf-8").splitlines() if "u-7f31" in line or "job_id=4182" in line]
    upload_lines = []
    thumb_lines = []
    nginx_lines = []
    for row in records:
        if row["filename"] == TARGET_NAME:
            continue
        post_id = int(Path(row["filename"]).stem)
        time = row["timestamp"]
        upload_lines.append(
            f"{time} event=upload.accepted request_id=req-hist-{post_id} board=po post_id={post_id} "
            f"upload_id=u-hist-{post_id} original_name={row['filename']} stored_path=/srv/sunchan/uploads/po/{row['filename']} "
            f"declared_type={row['type']} bytes={row['size']} sha256={row['sha256']}"
        )
        thumb_lines.append(
            f"{time} event=render.finish upload_id=u-hist-{post_id} renderer=archive-worker "
            f"thumbnail={row['thumb_path']} status=ok"
        )
        nginx_time = datetime.fromisoformat(time.replace("Z", "+00:00")).strftime("%d/%b/%Y:%H:%M:%S +0000")
        nginx_lines.append(
            f"198.51.100.{10 + post_id % 180} - - [{nginx_time}] \"GET /uploads/po/{row['filename']} HTTP/1.1\" "
            f"200 {row['size']} \"http://sunchan.test/po/\" \"Mozilla/5.0\" request_id=req-hist-{post_id}"
        )
    UPLOAD_LOG.write_text("\n".join(upload_lines + target_upload_lines) + "\n", encoding="utf-8")
    THUMB_LOG.write_text("\n".join(thumb_lines + target_thumb_lines) + "\n", encoding="utf-8")
    original_nginx = [line for line in NGINX_LOG.read_text(encoding="utf-8").splitlines() if line]
    NGINX_LOG.write_text("\n".join(nginx_lines + original_nginx) + "\n", encoding="utf-8")
    print(f"Generated {len(entries)} historical uploads, {len(entries)} thumbnails, and {len(records)} manifest rows")


if __name__ == "__main__":
    main()
