// Serves the requests of load.lerta at a free port of 127.0.0.1, which it prints first, on as many
// threads as its argument says.
package main

import (
	"encoding/json"
	"fmt"
	"io"
	"net"
	"net/http"
	"os"
	"runtime"
	"strconv"
)

type Item struct {
	ID   int      `json:"id"`
	Name string   `json:"name"`
	Tags []string `json:"tags"`
}

func main() {
	// Runs Go code on as many threads as the servers in Lerta and Node.js run event loops.
	threads := 1
	if len(os.Args) > 1 {
		var err error
		if threads, err = strconv.Atoi(os.Args[1]); err != nil || threads < 1 {
			panic("not a count of threads: " + os.Args[1])
		}
	}
	runtime.GOMAXPROCS(threads)
	http.HandleFunc("/hello", func(w http.ResponseWriter, r *http.Request) {
		io.WriteString(w, "Hello, world!")
	})
	http.HandleFunc("/json", func(w http.ResponseWriter, r *http.Request) {
		body, _ := json.Marshal(Item{ID: 1, Name: "lerta", Tags: []string{"fast", "small"}})
		w.Write(body)
	})
	http.HandleFunc("/echo", func(w http.ResponseWriter, r *http.Request) {
		body, _ := io.ReadAll(r.Body)
		w.Write(body)
	})
	listener, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		panic(err)
	}
	fmt.Println(listener.Addr().(*net.TCPAddr).Port)
	panic(http.Serve(listener, nil))
}
