package main

import (
	"log"
	"net/http"
)

func static() {
	// index.html is in there, so this works as intended
	http.Handle("/", http.FileServer(http.Dir("web/dist")))
}

func Serve() {
	static()
	addr := "0.0.0.0:3031"
	log.Printf("Admin service started at %s\n", addr)
	log.Fatal(http.ListenAndServe(addr, nil))
}
