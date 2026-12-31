#!/usr/bin/env python3
"""Seed deleted SunChan posts into a preserved SQLite WAL sidecar."""

from __future__ import annotations

import csv
import os
import shutil
import sqlite3
import tempfile
from pathlib import Path


CHALLENGE_DIR = Path(__file__).resolve().parent.parent
DATABASE = CHALLENGE_DIR / "rootfs-overlay/var/lib/sunchan/board.sqlite"
UPLOAD_MANIFEST = CHALLENGE_DIR / "author/historical-uploads.tsv"
SECRET_ID = 183950
SECRET_BODY = "I HAVE PROOF THAT MOOT WENT TO MOOTXICO"

DELETED_POSTS = [
    (183901, "2026-08-07T09:04:13Z", "wrong board, please remove"),
    (183905, "2026-08-07T09:26:45Z", "testing whether my post went through"),
    (183911, "2026-08-07T10:02:08Z", "does anyone still have yesterday's frog template?"),
    (183916, "2026-08-07T10:41:37Z", "double posted, janitor please delete this one"),
    (183922, "2026-08-07T11:19:54Z", "coupon link removed by moderation"),
    (183929, "2026-08-07T12:08:31Z", "off-topic argument moved to another board"),
    (183934, "2026-08-07T12:47:22Z", "accidentally uploaded the unfinished scan"),
    (183941, "2026-08-07T13:29:16Z", "duplicate papercraft request"),
    (183947, "2026-08-07T14:18:50Z", "please delete, filename contains my real name"),
    (SECRET_ID, "2026-08-07T15:42:19Z", SECRET_BODY),
    (183956, "2026-08-07T16:03:44Z", "reply to a thread that was already pruned"),
    (183962, "2026-08-07T16:51:27Z", "uploaded the wrong side of the pattern"),
    (183969, "2026-08-07T17:37:05Z", "spam post removed"),
    (183975, "2026-08-07T18:14:39Z", "request withdrawn after finding the archive"),
    (183982, "2026-08-07T19:06:11Z", "duplicate image, safe to remove"),
    (183989, "2026-08-07T20:22:53Z", "late-night off-topic thread"),
]


def populate_historical_uploads(connection: sqlite3.Connection) -> None:
    connection.execute("DROP TABLE IF EXISTS historical_uploads")
    connection.execute(
        """
        CREATE TABLE historical_uploads (
            filename TEXT PRIMARY KEY,
            declared_type TEXT NOT NULL,
            bytes INTEGER NOT NULL,
            sha256 TEXT NOT NULL,
            uploaded_utc TEXT NOT NULL,
            stored_path TEXT NOT NULL,
            thumbnail_path TEXT
        )
        """
    )
    if not UPLOAD_MANIFEST.exists():
        return
    with UPLOAD_MANIFEST.open(newline="", encoding="utf-8") as manifest_file:
        for row in csv.DictReader(manifest_file, delimiter="\t"):
            connection.execute(
                "INSERT INTO historical_uploads VALUES (?, ?, ?, ?, ?, ?, ?)",
                (
                    row["filename"],
                    row["type"],
                    int(row["size"]),
                    row["sha256"],
                    row["timestamp"],
                    f"/srv/sunchan/uploads/po/{row['filename']}",
                    row["thumb_path"] or None,
                ),
            )


def reset_base_database() -> None:
    connection = sqlite3.connect(DATABASE)
    connection.execute("PRAGMA wal_checkpoint(TRUNCATE)")
    connection.execute("PRAGMA journal_mode=DELETE")
    connection.execute("DROP TABLE IF EXISTS moderation_actions")
    populate_historical_uploads(connection)
    connection.execute(
        """
        CREATE TABLE moderation_actions (
            id INTEGER PRIMARY KEY,
            post_id INTEGER NOT NULL,
            board TEXT NOT NULL,
            action TEXT NOT NULL,
            reason TEXT NOT NULL,
            acted_utc TEXT NOT NULL
        )
        """
    )
    connection.commit()
    connection.execute("VACUUM")
    connection.close()
    Path(f"{DATABASE}-wal").unlink(missing_ok=True)
    Path(f"{DATABASE}-shm").unlink(missing_ok=True)


def create_wal_snapshot() -> None:
    reset_base_database()
    connection = sqlite3.connect(DATABASE)
    assert connection.execute("PRAGMA journal_mode=WAL").fetchone()[0] == "wal"
    connection.execute("PRAGMA wal_autocheckpoint=0")
    connection.execute("PRAGMA secure_delete=OFF")
    connection.execute("PRAGMA wal_checkpoint(TRUNCATE)")

    for action_id, (post_id, timestamp, body) in enumerate(DELETED_POSTS, start=1):
        connection.execute(
            "INSERT INTO posts VALUES (?, 'po', ?, ?, 'Anonymous', '', ?)",
            (post_id, post_id, timestamp, body),
        )
        connection.commit()
        connection.execute("DELETE FROM posts WHERE id = ?", (post_id,))
        connection.execute(
            "INSERT INTO moderation_actions VALUES (?, ?, 'po', 'delete', ?, ?)",
            (action_id, post_id, "off-topic or sensitive information", timestamp),
        )
        connection.commit()

    wal_path = Path(f"{DATABASE}-wal")
    shm_path = Path(f"{DATABASE}-shm")
    assert wal_path.exists() and shm_path.exists()
    assert SECRET_BODY.encode() in wal_path.read_bytes()
    assert SECRET_BODY.encode() not in DATABASE.read_bytes()

    with tempfile.TemporaryDirectory(dir=DATABASE.parent) as temporary:
        snapshot_dir = Path(temporary)
        snapshots = {
            DATABASE: snapshot_dir / DATABASE.name,
            wal_path: snapshot_dir / wal_path.name,
            shm_path: snapshot_dir / shm_path.name,
        }
        for source, destination in snapshots.items():
            shutil.copy2(source, destination)
        connection.close()
        for destination, snapshot in snapshots.items():
            os.replace(snapshot, destination)


def validate() -> None:
    uri = f"file:{DATABASE}?mode=ro"
    connection = sqlite3.connect(uri, uri=True)
    assert connection.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
    assert connection.execute("SELECT COUNT(*) FROM posts WHERE id = ?", (SECRET_ID,)).fetchone()[0] == 0
    assert connection.execute("SELECT COUNT(*) FROM moderation_actions").fetchone()[0] == len(DELETED_POSTS)
    connection.close()
    wal_path = Path(f"{DATABASE}-wal")
    assert SECRET_BODY.encode() in wal_path.read_bytes()
    print(f"Created {wal_path.name} with {len(DELETED_POSTS)} deleted posts")


if __name__ == "__main__":
    create_wal_snapshot()
    validate()
