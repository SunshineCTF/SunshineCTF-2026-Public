"""Bureau archive service.

Binds to loopback only. Not reachable from outside the container -- it exists
to serve the station feed to the public console and to render archival PDF
reports for bureau staff.
"""
import base64
import json
import subprocess

from flask import Flask, Response, request

from feed import observation

app = Flask(__name__)

WKHTMLTOPDF = "/bin/wkhtmltopdf"
RENDER_TIMEOUT = 20

API_INDEX = """PUNXSUTAWNEY ORBITAL WEATHER AUTHORITY -- BUREAU ARCHIVE (internal)
====================================================================
Staff endpoints. Do not expose to the public console.

  GET  /feed
       Current randomised observation for station PUNX-1, as JSON.

  GET  /health
       Liveness probe.

  POST /report
       Render an archival PDF from a report body.
       Content-Type: application/x-www-form-urlencoded
       Fields:
         content  report contents
         title    optional document title

       Example:
         POST /report HTTP/1.1
         Host: 127.0.0.1:8000
         Content-Type: application/x-www-form-urlencoded
         Content-Length: 40

         content=%3Ch1%3EFeb+2+Summary%3C%2Fh1%3E

       Returns JSON. The microfilm scanner cannot take binary over the
       wire, so the document comes back base64 in the `data` field.

NOTE(ops): This application is NOT to be published. It has been restricted to
localhost for maintenance and testing purposes; mainly updating from wkhtmltopdf 0.12.5

"""


@app.get("/")
def index():
    return Response(API_INDEX, mimetype="text/plain")


@app.get("/health")
def health():
    return Response("ok\n", mimetype="text/plain")


@app.get("/feed")
def feed():
    return Response(
        json.dumps(observation(), indent=2) + "\n",
        mimetype="application/json",
    )


@app.post("/report")
def report():
    content = request.form.get("content")
    if content is None:
        content = request.get_data(as_text=True)
    if not content.strip():
        return Response("report body required\n", status=400, mimetype="text/plain")

    title = request.form.get("title", "Bureau Archive Report")
    document = (
        "<html><head><meta charset='utf-8'><title>"
        + title
        + "</title></head><body>"
        + content
        + "</body></html>"
    )

    # --no-pdf-compression keeps archive text greppable for the microfilm scanner.
    try:
        proc = subprocess.run(
            [WKHTMLTOPDF, "--no-pdf-compression", "-q", "-", "-"],
            input=document.encode("utf-8", "replace"),
            capture_output=True,
            timeout=RENDER_TIMEOUT,
        )
    except subprocess.TimeoutExpired:
        return Response("render timed out\n", status=504, mimetype="text/plain")

    if proc.returncode != 0 or not proc.stdout.startswith(b"%PDF"):
        detail = proc.stderr.decode("utf-8", "replace")[:500] or "unknown render error"
        return Response("render failed: " + detail + "\n", status=500, mimetype="text/plain")

    # The microfilm scanner reads JSON, so the document travels base64.
    return Response(
        json.dumps(
            {
                "document": "archive-feb-02.pdf",
                "bytes": len(proc.stdout),
                "encoding": "base64",
                "data": base64.b64encode(proc.stdout).decode("ascii"),
            },
            indent=2,
        )
        + "\n",
        mimetype="application/json",
    )


if __name__ == "__main__":
    # Loopback only. The public console reaches this; the internet does not.
    app.run(host="127.0.0.1", port=8000, debug=False)
