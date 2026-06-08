# zlib v1.2.12 优化 Patch 原理与使用指南

## 项目介绍

zlib 是通用的 DEFLATE 压缩库，提供 zlib、gzip 和 raw DEFLATE 数据格式支持。本交付件以开源 zlib `v1.2.12` tag 为基线，提供单独优化patch。
该优化主要面向 Linux AArch64 平台，尤其是鲲鹏处理器。它保持 zlib 对外 API、ABI 主版本和压缩数据格式兼容，通过 ARM NEON/SVE、CRC 指令、宽字读写、Huffman 快速表和压缩匹配算法调整，降低压缩、解压热路径的指令与内存访问开销。

## 优化原理

### 压缩路径

1. AArch64 下使用 CRC32 指令计算 4 字节哈希，减少逐字节滚动哈希开销；其他架构保留通用实现。
2. 最长匹配比较改为按机器字批量异或，并通过 `ctz` 快速定位首个不同字节，减少逐字节比较和分支。
3. 压缩级别 1 到 3 使用精简的快速匹配路径；级别 4 到 6 使用新的 `deflate_medium` 延迟匹配流程；高级别调整哈希链搜索参数，控制搜索成本。
4. AArch64 滑动窗口哈希表更新使用 NEON 或 SVE 饱和减法批量处理。
5. 最小优化匹配长度使用 4 字节，提高 CRC 哈希和宽字比较的利用率。该策略可能使压缩输出字节序列和压缩率与原版略有差异，但输出仍是标准 DEFLATE 数据。

### 比特流编码

1. deflate 位缓冲区从 16 位扩展到 64 位，减少频繁写出短比特段的次数。
2. 长度码和距离码使用预计算组合表，将码字、extra bits 和基础值合并处理。
3. 小端平台使用 16、32、64 位批量写入 pending buffer，降低字节级写入开销。

### 解压路径

1. 当输入和输出缓冲区足够大时，构建更宽的 Huffman 快速解码表，将符号、码长、基础值和 extra bits 信息合并到表项。
2. 快速循环使用 64 位小端输入读取，降低补充 bit buffer 的频率。
3. NEON/SVE 路径使用向量化 chunk copy 处理普通和重叠匹配复制，提升 inflate 输出阶段吞吐。
4. 输入或输出空间不足时自动回退到原有解码表和状态机路径，保证流式、小缓冲区场景的正确性。

### Adler-32 与平台选择

1. 支持 dot-product 的 AArch64 CPU 使用 NEON DOT 指令计算 Adler-32。
2. 使用 `--sve` 配置时启用 SVE Adler-32、滑动哈希和解压复制路径。
3. 默认 AArch64 构建会运行 `check_cpu_feature_dot.sh` 探测 DOT 指令；不支持 DOT 时仍使用 ARMv8 CRC 和 NEON 解压路径。

## 环境要求

- 推荐环境：Linux AArch64、鲲鹏处理器、GCC 或兼容编译器。
- 默认模式需要 ARMv8 CRC 和 NEON；DOT 指令会在构建时探测。
- SVE 模式要求编译器和运行 CPU 均支持 SVE。
- 需要 `tar`、`make`，以及 `git` 或 `patch`。
- 建议在目标 AArch64 机器上原生编译。当前 `configure` 的自动架构选择依赖本机 `uname` 结果，不适合作为通用交叉编译配置。
- patch 中的构建加固和链接参数主要面向 Linux，macOS、Windows 及其他 Unix 平台不属于本交付件的验证范围。

## 快速上手

在交付件目录执行：

```sh
chmod +x build.sh
./build.sh
```

脚本会完成以下操作：

1. 在 `tmp/` 下创建独立构建目录。
2. 解包 `zlib-1.2.12.tar.gz`。
3. 校验并应用 `zlib-optimizs-v1.2.12.patch`。
4. 执行 `configure` 和并行编译。
5. 默认执行 `make test`。
6. 默认安装到本次构建目录的 `install/` 子目录。

脚本结束时会打印源码构建目录和安装目录。

### SVE 构建

仅在目标 CPU 和编译器确认支持 SVE 时执行：

```sh
./build.sh --sve
```

SVE 是编译期选择，不包含运行时自动降级。SVE 版本不能部署到不支持 SVE 的 CPU。

### 常用构建参数

```sh
JOBS=16 ./build.sh
RUN_TESTS=0 ./build.sh
RUN_INSTALL=0 ./build.sh
BUILD_DIR=tmp/zlib-opt-build ./build.sh
INSTALL_PREFIX=/opt/zlib-1.2.12-opt ./build.sh
```

`BUILD_DIR` 指定的目录不能预先存在。未指定时，脚本会在 `tmp/` 下创建随机命名目录。

## 手工应用 Patch

```sh
mkdir -p tmp/manual
tar -xzf zlib-1.2.12.tar.gz -C tmp/manual --strip-components=1
cd tmp/manual

git apply --check --whitespace=nowarn ../../zlib-optimizs-v1.2.12.patch
git apply --whitespace=nowarn ../../zlib-optimizs-v1.2.12.patch

./configure --prefix="$PWD/install"
make -j"$(nproc)"
make test
make install
```

没有 Git 时可使用：

```sh
patch -p1 < ../../zlib-optimizs-v1.2.12.patch
```

patch 应应用到干净的 zlib v1.2.12 源码。其他 zlib 版本或已经修改过的源码可能产生冲突，不建议强制应用。

## 使用优化库

安装后的头文件和库位于脚本打印的安装目录中。动态链接程序可通过安装路径或 `LD_LIBRARY_PATH` 选择优化库：

```sh
export LD_LIBRARY_PATH=/path/to/install/lib:${LD_LIBRARY_PATH:-}
ldd /path/to/application | grep libz
```

也可以在构建上层软件时显式指定：

```sh
CPPFLAGS="-I/path/to/install/include" \
LDFLAGS="-L/path/to/install/lib" \
./configure
```

zlib API 使用方式与开源 v1.2.12 保持一致。替换系统 `libz.so` 前，应先在隔离环境验证依赖程序，不建议直接覆盖操作系统自带库。

## 验证建议

1. 保留 `make test`，确认静态库和共享库的 example、minigzip 测试通过。
2. 使用真实业务数据分别测试压缩吞吐、解压吞吐、压缩率和 CPU 占用。
3. 使用原版 zlib 解压优化版生成的数据，并使用优化版解压原版数据，验证双向格式兼容。
4. 使用 `ldd` 确认业务程序实际加载的是优化后的 `libz.so.1`。
5. 在 SVE 和非 SVE 机器分别构建和部署，避免将 SVE 二进制复制到不支持 SVE 的环境。

## 注意事项

- 性能收益与数据分布、压缩级别、输入块大小、编译器和 CPU 微架构有关，应以业务压测结果为准。
- 压缩匹配启发式和链长参数已调整，压缩率可能与原版 v1.2.12 略有差异。
- 本交付件基于历史版本 v1.2.12。用于生产环境前，需要结合业务安全要求评估上游后续修复和版本维护策略。
- 优化源码包含其文件中声明的 zlib、ARM/Chromium BSD、MIT 及 Huawei 版权与许可说明，分发时应保留原有声明。
