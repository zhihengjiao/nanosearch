FROM python:3.11-slim

# Install Java for Pyserini/Lucene
RUN apt-get update && apt-get install -y \
    default-jdk \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY services/recall/requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY proto/ /app/proto/
RUN mkdir -p /app/proto_gen \
    && python -m grpc_tools.protoc \
    -I/app/proto \
    --python_out=/app/proto_gen \
    --grpc_python_out=/app/proto_gen \
    /app/proto/recall.proto

COPY services/recall/ /app/

ENV PYTHONUNBUFFERED=1
ENV GRPC_PORT=50051

EXPOSE 50051

CMD ["python", "server.py"]
