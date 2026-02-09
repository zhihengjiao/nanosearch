#!/bin/bash
# Setup script for Hetzner CPX31 (4 vCPU, 8GB RAM, Ubuntu 22.04)
set -euo pipefail

echo "=== Hetzner CPX31 Setup for Multi-Stage Search ==="

# --- System updates ---
echo "[1/5] Updating system..."
apt-get update && apt-get upgrade -y

# --- Install Docker ---
echo "[2/5] Installing Docker..."
if ! command -v docker &> /dev/null; then
    curl -fsSL https://get.docker.com | sh
    systemctl enable docker
    systemctl start docker
fi

# --- Install Docker Compose ---
echo "[3/5] Installing Docker Compose..."
if ! command -v docker-compose &> /dev/null; then
    COMPOSE_VERSION="v2.26.0"
    curl -fSL "https://github.com/docker/compose/releases/download/${COMPOSE_VERSION}/docker-compose-$(uname -s)-$(uname -m)" \
        -o /usr/local/bin/docker-compose
    chmod +x /usr/local/bin/docker-compose
fi

# --- Tune system ---
echo "[4/5] Tuning system parameters..."
cat >> /etc/sysctl.conf <<'EOF'
# Search pipeline tuning
vm.overcommit_memory=1
net.core.somaxconn=1024
net.ipv4.tcp_max_syn_backlog=1024
EOF
sysctl -p

# --- Deploy ---
echo "[5/5] Ready to deploy!"
echo ""
echo "Next steps:"
echo "  1. Clone the repo:  git clone <repo-url> && cd multi-stage-search"
echo "  2. Build images:    docker-compose build"
echo "  3. Download data:   docker-compose run --rm recall-service bash /app/data/download_msmarco.sh"
echo "  4. Start services:  docker-compose up -d"
echo "  5. Check health:    curl http://localhost:8080/health"
echo "  6. Run benchmark:   python3 benchmark/run_benchmark.py"
echo ""
echo "Monitoring:"
echo "  - Prometheus: http://<server-ip>:9091"
echo "  - Grafana:    http://<server-ip>:3000 (admin/admin)"
