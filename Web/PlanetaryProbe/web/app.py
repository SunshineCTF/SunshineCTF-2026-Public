import os, psycopg2
from flask import Flask, request, render_template
from guard import bool_response

app = Flask(__name__)

DB_HOST = os.getenv("DB_HOST", "db")
DB_NAME = os.getenv("DB_NAME", "spacedb")
DB_USER = os.getenv("DB_USER", "postgres")
DB_PASS = os.getenv("DB_PASS", "alwardt")

def get_db():
    return psycopg2.connect(
        host=DB_HOST, dbname=DB_NAME, user=DB_USER, password=DB_PASS
    )

@app.after_request
def no_db_errors(resp):
    # keep it “blind”: no stack traces or hints
    resp.headers["X-Response"] = "probe"
    return resp

@app.route("/")
def index():
    return render_template("base.html")

# VULNERABLE blind SQLi endpoint
@app.route("/probe")
def probe():
    planet = request.args.get("planet", "")
    # Deliberately unsafe string interpolation (the vulnerability)
    q = f"SELECT id FROM planets WHERE name = '{planet.lower()}' LIMIT 1;"

    try:
        with get_db() as conn:
            with conn.cursor() as cur:
                cur.execute(q)                # Blind execution
                row = cur.fetchone()
                found = bool(row)
    except Exception:
        # even on SQL errors, just respond like NOT FOUND to keep it blind
        found = False

    return render_template(bool_response(found))

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=3000, debug=False)
