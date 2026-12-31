FROM python:3.12-slim

COPY --from=ghcr.io/astral-sh/uv:0.9.9 /uv /bin/uv

ENV UV_COMPILE_BYTECODE=1 \
    UV_LINK_MODE=copy \
    UV_PROJECT_ENVIRONMENT=/usr/local

COPY pyproject.toml uv.lock /build/
WORKDIR /build
RUN uv sync --frozen --no-dev && rm -rf /build /root/.cache

WORKDIR /app

COPY app/ .
COPY flag.txt /app/flag.txt

EXPOSE 5000

CMD ["python", "app.py"]
