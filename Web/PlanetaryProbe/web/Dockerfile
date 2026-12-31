FROM python:3.11-slim

# Add non-root user for container to run as
RUN addgroup --system webgroup && adduser --system --ingroup webgroup alwardt
WORKDIR /app

COPY requirements.txt /app/
RUN pip install --no-cache-dir -r requirements.txt

COPY . /app
USER alwardt

EXPOSE 3000
CMD ["python3", "app.py"]
