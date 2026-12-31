package main

import (
	"context"
	"errors"
	"log"
	"net/http"
	"os"
	"os/signal"
	"path/filepath"
	"syscall"
	"time"
)

func main() {
	root := "public"

	addr := os.Getenv("ADDR")
	if addr == "" {
		addr = "0.0.0.0:8080"
	}
	dir := http.Dir(root)
	files := http.FileServer(dir)
	http.HandleFunc("/", func(w http.ResponseWriter, r *http.Request) {
		// caches (browser, Cloudflare) must revalidate, so deploys show up immediately
		w.Header().Set("Cache-Control", "no-cache")
		f, err := dir.Open(r.URL.Path)
		if errors.Is(err, os.ErrNotExist) {
			serveNotFound(w, root)
			return
		}
		if err == nil {
			f.Close()
		}
		files.ServeHTTP(w, r)
	})
	server := &http.Server{Addr: addr, Handler: nil}

	log.Printf("server on http://%s/", addr)
	go func() {
		if err := server.ListenAndServe(); err != nil && err != http.ErrServerClosed {
			log.Fatalf("server failed: %v", err)
		}
	}()

	ctx, shutdown := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer shutdown()
	<-ctx.Done()

	shutdownCtx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()
	if err := server.Shutdown(shutdownCtx); err != nil {
		log.Fatalf("server shutdown failed: %v", err)
	}
}

func serveNotFound(w http.ResponseWriter, root string) {
	page, err := os.ReadFile(filepath.Join(root, "404", "index.html"))
	if err != nil {
		http.Error(w, "404 page not found", http.StatusNotFound)
		return
	}
	w.Header().Set("Content-Type", "text/html; charset=utf-8")
	w.WriteHeader(http.StatusNotFound)
	w.Write(page)
}
