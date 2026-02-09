cc_library(
    name = "fusion",
    srcs = ["orchestrator/fusion.cpp"],
    hdrs = ["orchestrator/fusion.h"],
    strip_include_prefix = "",
    visibility = ["//visibility:public"],
)

cc_library(
    name = "mmr",
    srcs = ["reranker/mmr.cpp"],
    hdrs = ["reranker/mmr.h"],
    strip_include_prefix = "",
    deps = [":fusion"],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "dedup",
    srcs = ["reranker/dedup.cpp"],
    hdrs = ["reranker/dedup.h"],
    strip_include_prefix = "",
    deps = [":fusion"],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "freshness",
    srcs = ["reranker/freshness.cpp"],
    hdrs = ["reranker/freshness.h"],
    strip_include_prefix = "",
    deps = [":fusion"],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "circuit_breaker",
    srcs = ["circuit_breaker/circuit_breaker.cpp"],
    hdrs = ["circuit_breaker/circuit_breaker.h"],
    strip_include_prefix = "",
    deps = ["@spdlog"],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "query_cache",
    srcs = ["cache/query_cache.cpp"],
    hdrs = ["cache/query_cache.h"],
    strip_include_prefix = "",
    deps = [
        "@hiredis",
        "@spdlog",
    ],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "stage_metrics",
    srcs = ["metrics/stage_metrics.cpp"],
    hdrs = ["metrics/stage_metrics.h"],
    strip_include_prefix = "",
    deps = [
        "@prometheus_cpp//core",
        "@prometheus_cpp//pull",
    ],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "rate_limiter",
    srcs = ["gateway/rate_limiter.cpp"],
    hdrs = ["gateway/rate_limiter.h"],
    strip_include_prefix = "",
    visibility = ["//visibility:public"],
)

cc_library(
    name = "search_service",
    srcs = ["orchestrator/search_service.cpp"],
    hdrs = ["orchestrator/search_service.h"],
    strip_include_prefix = "",
    deps = [
        ":circuit_breaker",
        ":dedup",
        ":freshness",
        ":fusion",
        ":mmr",
        ":query_cache",
        ":stage_metrics",
        "//proto:ranker_cc_grpc",
        "//proto:ranker_cc_proto",
        "//proto:recall_cc_grpc",
        "//proto:recall_cc_proto",
        "@com_github_grpc_grpc//:grpc++",
        "@nlohmann_json//:json",
        "@spdlog",
    ],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "http_handler",
    srcs = ["gateway/http_handler.cpp"],
    hdrs = ["gateway/http_handler.h"],
    strip_include_prefix = "",
    deps = [
        ":rate_limiter",
        ":search_service",
        ":stage_metrics",
        "@cpp_httplib//:httplib",
        "@nlohmann_json//:json",
        "@spdlog",
    ],
    visibility = ["//visibility:public"],
)

cc_binary(
    name = "search-engine",
    srcs = ["main.cpp"],
    deps = [
        ":http_handler",
        ":query_cache",
        ":search_service",
        ":stage_metrics",
        "@nlohmann_json//:json",
        "@spdlog",
        "@yaml_cpp//:yaml-cpp",
    ],
    data = ["config.yaml"],
    visibility = ["//visibility:public"],
)
