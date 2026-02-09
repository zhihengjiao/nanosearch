workspace(name = "nanosearch")

load("@bazel_tools//tools/build_defs/repo:http.bzl", "http_archive")

# --- Rules Proto ---
http_archive(
    name = "rules_proto",
    sha256 = "6fb6767d1bef535310547e03247f7518b03487740c11b6c6adb7952033fe1295",
    strip_prefix = "rules_proto-6.0.2",
    url = "https://github.com/bazelbuild/rules_proto/releases/download/6.0.2/rules_proto-6.0.2.tar.gz",
)
load("@rules_proto//proto:repositories.bzl", "rules_proto_dependencies")
rules_proto_dependencies()

# --- gRPC ---
http_archive(
    name = "com_github_grpc_grpc",
    sha256 = "a228f4e820ca2e2daee037b1eb25d1bae3fa0c0e1b2c5df6b1c31d1d0e9add64",
    strip_prefix = "grpc-1.62.0",
    urls = ["https://github.com/grpc/grpc/archive/refs/tags/v1.62.0.tar.gz"],
)
load("@com_github_grpc_grpc//bazel:grpc_deps.bzl", "grpc_deps")
grpc_deps()
load("@com_github_grpc_grpc//bazel:grpc_extra_deps.bzl", "grpc_extra_deps")
grpc_extra_deps()

# --- cpp-httplib (header-only) ---
http_archive(
    name = "cpp_httplib",
    build_file_content = """
cc_library(
    name = "httplib",
    hdrs = ["httplib.h"],
    visibility = ["//visibility:public"],
)
""",
    sha256 = "5a450d2e88a14af9a7df10e3471e8d7dbe3c7a0dce49b2b5e01e3ee03234e0f9",
    strip_prefix = "cpp-httplib-0.15.3",
    urls = ["https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.15.3.tar.gz"],
)

# --- nlohmann/json ---
http_archive(
    name = "nlohmann_json",
    build_file_content = """
cc_library(
    name = "json",
    hdrs = ["include/nlohmann/json.hpp"],
    includes = ["include"],
    visibility = ["//visibility:public"],
)
""",
    sha256 = "a22461d13119ac5c78f205d3df1db13403e58ce1bb1794edc9313677313f4a9d",
    strip_prefix = "json-3.11.3",
    urls = ["https://github.com/nlohmann/json/releases/download/v3.11.3/include.zip"],
)

# --- spdlog ---
http_archive(
    name = "spdlog",
    build_file_content = """
cc_library(
    name = "spdlog",
    hdrs = glob(["include/**/*.h"]),
    includes = ["include"],
    defines = ["SPDLOG_HEADER_ONLY"],
    visibility = ["//visibility:public"],
)
""",
    sha256 = "1586508029a7d0670dfcb2d97575dcdc242d3868a259742b69f100801ab4e16b",
    strip_prefix = "spdlog-1.14.1",
    urls = ["https://github.com/gabime/spdlog/archive/refs/tags/v1.14.1.tar.gz"],
)

# --- yaml-cpp ---
http_archive(
    name = "yaml_cpp",
    build_file_content = """
cc_library(
    name = "yaml-cpp",
    srcs = glob(["src/**/*.cpp"]),
    hdrs = glob(["include/**/*.h"]),
    includes = ["include"],
    visibility = ["//visibility:public"],
)
""",
    sha256 = "43e6a9fcb146f7b4d3c1a3480be283c49e0e4e1b0a08e40e6a03ec2dbb3c8b40",
    strip_prefix = "yaml-cpp-0.8.0",
    urls = ["https://github.com/jbeder/yaml-cpp/archive/refs/tags/0.8.0.tar.gz"],
)

# --- hiredis ---
http_archive(
    name = "hiredis",
    build_file_content = """
cc_library(
    name = "hiredis",
    srcs = [
        "alloc.c",
        "async.c",
        "dict.c",
        "hiredis.c",
        "net.c",
        "read.c",
        "sds.c",
        "sockcompat.c",
    ],
    hdrs = glob(["*.h"]),
    visibility = ["//visibility:public"],
)
""",
    sha256 = "4cd59a8f2b4efab8a6d8bfce67d72cf472d87297c7b475ee2e1e8a6888361f50",
    strip_prefix = "hiredis-1.2.0",
    urls = ["https://github.com/redis/hiredis/archive/refs/tags/v1.2.0.tar.gz"],
)

# --- prometheus-cpp ---
http_archive(
    name = "prometheus_cpp",
    sha256 = "48dbad454d314b836cc667ec4def93ec4a6e4255fc8846f7882e3c72a8de3eb5",
    strip_prefix = "prometheus-cpp-1.2.4",
    urls = ["https://github.com/jupp0r/prometheus-cpp/releases/download/v1.2.4/prometheus-cpp-with-submodules.tar.gz"],
)
load("@prometheus_cpp//bazel:repositories.bzl", "prometheus_cpp_repositories")
prometheus_cpp_repositories()
