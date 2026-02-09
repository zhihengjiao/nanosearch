FROM python:3.11-slim

WORKDIR /app

COPY services/rank/requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY proto/ /app/proto/
RUN mkdir -p /app/proto_gen \
    && python -m grpc_tools.protoc \
    -I/app/proto \
    --python_out=/app/proto_gen \
    --grpc_python_out=/app/proto_gen \
    /app/proto/recall.proto \
    /app/proto/ranker.proto

COPY services/rank/ /app/

ENV PYTHONUNBUFFERED=1
ENV GRPC_PORT=50052

EXPOSE 50052

CMD ["python", "server.py"]
