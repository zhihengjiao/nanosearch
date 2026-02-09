#!/usr/bin/env python3
"""Benchmark script for the multi-stage search pipeline."""

import argparse
import json
import statistics
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from urllib.request import urlopen, Request
from urllib.error import URLError


SAMPLE_QUERIES = [
    "what is machine learning",
    "how does photosynthesis work",
    "capital of france",
    "benefits of exercise",
    "python programming language",
    "what causes earthquakes",
    "history of the internet",
    "how to make coffee",
    "climate change effects",
    "quantum computing explained",
    "best practices for software engineering",
    "how does wifi work",
    "nutritional value of eggs",
    "renewable energy sources",
    "how to learn a new language",
    "what is blockchain technology",
    "theory of relativity",
    "how vaccines work",
    "artificial intelligence applications",
    "solar system planets",
]


def search(base_url: str, query: str, page_size: int = 10) -> dict:
    """Send a search request and return timing info."""
    url = f"{base_url}/search?q={query}&page_size={page_size}"
    start = time.monotonic()

    try:
        req = Request(url)
        with urlopen(req, timeout=5) as resp:
            data = json.loads(resp.read().decode())
            elapsed_ms = (time.monotonic() - start) * 1000
            return {
                "query": query,
                "status": "ok",
                "latency_ms": elapsed_ms,
                "server_latency_ms": data.get("latency_ms", 0),
                "num_results": len(data.get("results", [])),
            }
    except URLError as e:
        elapsed_ms = (time.monotonic() - start) * 1000
        return {
            "query": query,
            "status": "error",
            "error": str(e),
            "latency_ms": elapsed_ms,
        }


def run_benchmark(base_url: str, num_queries: int, concurrency: int,
                  page_size: int):
    """Run the benchmark."""
    queries = (SAMPLE_QUERIES * ((num_queries // len(SAMPLE_QUERIES)) + 1))[:num_queries]

    print(f"Benchmark: {num_queries} queries, concurrency={concurrency}, "
          f"page_size={page_size}")
    print(f"Target: {base_url}")
    print("-" * 60)

    results = []
    errors = 0
    start = time.monotonic()

    with ThreadPoolExecutor(max_workers=concurrency) as executor:
        futures = {
            executor.submit(search, base_url, q, page_size): q
            for q in queries
        }
        for future in as_completed(futures):
            result = future.result()
            results.append(result)
            if result["status"] != "ok":
                errors += 1

    total_time = time.monotonic() - start

    # Calculate stats
    latencies = [r["latency_ms"] for r in results if r["status"] == "ok"]
    if not latencies:
        print("ERROR: All requests failed!")
        return

    latencies.sort()
    p50 = latencies[len(latencies) // 2]
    p95 = latencies[int(len(latencies) * 0.95)]
    p99 = latencies[int(len(latencies) * 0.99)]
    avg = statistics.mean(latencies)
    qps = len(results) / total_time

    print(f"\nResults ({len(results)} requests in {total_time:.1f}s):")
    print(f"  QPS:     {qps:.1f}")
    print(f"  Avg:     {avg:.1f}ms")
    print(f"  P50:     {p50:.1f}ms")
    print(f"  P95:     {p95:.1f}ms")
    print(f"  P99:     {p99:.1f}ms")
    print(f"  Min:     {min(latencies):.1f}ms")
    print(f"  Max:     {max(latencies):.1f}ms")
    print(f"  Errors:  {errors}/{len(results)} ({100*errors/len(results):.1f}%)")

    # Per-query detail (first 5)
    print(f"\nSample results:")
    for r in results[:5]:
        if r["status"] == "ok":
            print(f"  [{r['latency_ms']:.0f}ms] q=\"{r['query']}\" "
                  f"results={r['num_results']}")
        else:
            print(f"  [ERROR] q=\"{r['query']}\" error={r['error']}")


def main():
    parser = argparse.ArgumentParser(description="Search pipeline benchmark")
    parser.add_argument("--url", default="http://localhost:8080",
                        help="Base URL of search-engine")
    parser.add_argument("--queries", type=int, default=100,
                        help="Number of queries")
    parser.add_argument("--concurrency", type=int, default=4,
                        help="Concurrent requests")
    parser.add_argument("--page-size", type=int, default=10,
                        help="Results per page")
    args = parser.parse_args()

    run_benchmark(args.url, args.queries, args.concurrency, args.page_size)


if __name__ == "__main__":
    main()
