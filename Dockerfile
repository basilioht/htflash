# ============================================================================
#  Dockerfile - build HTflash.exe tren MAY ANH bang 1 lenh (khong can eVC4/VM)
#  Yeu cau: cai Docker Desktop (Windows) hoac Docker (Linux).
#
#  BUOC 1 (build, lan dau ~30-45 phut, tu dong):
#     docker build -t htflash .
#  BUOC 2 (lay file ra thu muc hien tai):
#     Windows PowerShell:  docker run --rm -v ${PWD}:/out htflash
#     Linux/Mac:           docker run --rm -v "$PWD:/out" htflash
#  => HTflash.exe nam trong thu muc hien tai.
#
#  Sua HTflash.c roi chay lai 2 buoc tren (buoc 1 lan sau nhanh, co cache).
# ============================================================================
FROM ubuntu:22.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential flex bison texinfo libtool autoconf automake gawk \
    libgmp-dev libmpfr-dev libmpc-dev git wget ca-certificates file python3 && \
    rm -rf /var/lib/apt/lists/*

# Build toolchain cegcc arm-mingw32ce (ENLYZE fork)
RUN git clone --depth 1 https://github.com/m32/cegcc-build.git /tmp/cegcc-build && \
    cd /tmp/cegcc-build && git submodule update --init --recursive --depth 1 && \
    ./build_cf.sh /opt/cegcc arm-mingw32ce && \
    rm -rf /tmp/cegcc-build
ENV PATH="/opt/cegcc/bin:${PATH}"

WORKDIR /work
COPY HTflash.c .
RUN arm-mingw32ce-gcc -O2 -mwindows -DUNICODE -D_UNICODE -o HTflash.exe HTflash.c -lcoredll && \
    file HTflash.exe

CMD ["sh","-c","mkdir -p /out && cp /work/HTflash.exe /out/ && echo '=== HTflash.exe da copy ra thu muc hien tai ==='"]
