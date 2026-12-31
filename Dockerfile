FROM golang:1.25-alpine AS build

WORKDIR /app

COPY go.mod main.go ./

RUN CGO_ENABLED=0 go build \
    -trimpath \
    -ldflags="-s -w" \
    -o /server .

FROM docker.io/emscripten/emsdk:7.0.0 AS build-wasm

# working checkout hash
ARG RAYLIB_COMMIT=0dedaf3066ffd0a63b5899385f59055a915f839c

WORKDIR /raylib

RUN git init -q . \
    && git remote add origin https://github.com/raysan5/raylib.git \
    && git fetch -q --depth 1 origin "$RAYLIB_COMMIT" \
    && git checkout -q FETCH_HEAD \
    && make -C src PLATFORM=PLATFORM_WEB CUSTOM_CFLAGS="-DSUPPORT_FILEFORMAT_JPG=1" -j"$(nproc)"

# front page moon shader demo
WORKDIR /app

COPY public/moon.c public/2k_moon.jpg ./
COPY public/resources ./resources

RUN mkdir out && emcc moon.c \
    -Os \
    -DPLATFORM_WEB \
    -I /raylib/src \
    /raylib/src/libraylib.web.a \
    -s USE_GLFW=3 \
    -s ALLOW_MEMORY_GROWTH=1 \
    --preload-file 2k_moon.jpg@2k_moon.jpg \
    --preload-file resources@resources \
    -o out/moon.js

# magnetic field simulation
WORKDIR /app/magnetic-field

COPY public/magnetic-field/native/ ./

RUN mkdir out && emcc main.c \
    -Os \
    -DPLATFORM_WEB \
    -I /raylib/src \
    /raylib/src/libraylib.web.a \
    -s USE_GLFW=3 \
    -s ALLOW_MEMORY_GROWTH=1 \
    --preload-file ./assets@assets \
    -o out/magnetic-field.js

FROM scratch

WORKDIR /app

COPY --from=build /server /server
COPY public ./public
COPY --from=build-wasm /app/out/ ./public/
COPY --from=build-wasm /app/magnetic-field/out/ ./public/magnetic-field/

USER 65532:65532

EXPOSE 8080

ENV ADDR=0.0.0.0:8080

ENTRYPOINT ["/server"]
