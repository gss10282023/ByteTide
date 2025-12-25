FROM ubuntu:24.04 AS build

RUN apt-get update && apt-get install -y --no-install-recommends \
  build-essential \
  ca-certificates \
  && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

RUN make clean && make release

FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
  ca-certificates \
  && rm -rf /var/lib/apt/lists/*

COPY --from=build /src/pkgmain /usr/local/bin/pkgmain
COPY --from=build /src/pkgmake /usr/local/bin/pkgmake
COPY --from=build /src/btided /usr/local/bin/btided
COPY --from=build /src/btidectl /usr/local/bin/btidectl
COPY --from=build /src/btide /usr/local/bin/btide

WORKDIR /work
CMD ["bash"]
