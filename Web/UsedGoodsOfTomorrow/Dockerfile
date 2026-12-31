FROM ghcr.io/astral-sh/uv:python3.12-bookworm-slim

ENV UV_COMPILE_BYTECODE=1 \
    UV_LINK_MODE=copy \
    UV_PROJECT_ENVIRONMENT=/opt/venv \
    PATH="/opt/venv/bin:$PATH"

WORKDIR /src
COPY pyproject.toml uv.lock ./
RUN uv sync --locked --no-dev

WORKDIR /app
COPY app/ .

COPY flag.txt /flag.txt

EXPOSE 8025

CMD ["python", "app.py"]
