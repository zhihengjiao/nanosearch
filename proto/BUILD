load("@rules_proto//proto:defs.bzl", "proto_library")
load("@com_github_grpc_grpc//bazel:cc_grpc_library.bzl", "cc_grpc_library")

proto_library(
    name = "recall_proto",
    srcs = ["recall.proto"],
    visibility = ["//visibility:public"],
)

cc_proto_library(
    name = "recall_cc_proto",
    deps = [":recall_proto"],
    visibility = ["//visibility:public"],
)

cc_grpc_library(
    name = "recall_cc_grpc",
    srcs = [":recall_proto"],
    grpc_only = True,
    deps = [":recall_cc_proto"],
    visibility = ["//visibility:public"],
)

proto_library(
    name = "ranker_proto",
    srcs = ["ranker.proto"],
    deps = [":recall_proto"],
    visibility = ["//visibility:public"],
)

cc_proto_library(
    name = "ranker_cc_proto",
    deps = [":ranker_proto"],
    visibility = ["//visibility:public"],
)

cc_grpc_library(
    name = "ranker_cc_grpc",
    srcs = [":ranker_proto"],
    grpc_only = True,
    deps = [":ranker_cc_proto"],
    visibility = ["//visibility:public"],
)
