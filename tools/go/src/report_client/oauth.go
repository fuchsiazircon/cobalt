package report_client

import (
	"encoding/base64"
	"fmt"
	"golang.org/x/oauth2"
	"golang.org/x/oauth2/google"
	"math/rand"
	"net"
	"net/http"
	"runtime"
)

func Auth() {
	fmt.Println(runtime.Version())
	clientId := "765057533134-k4a7jrpqcmvq0tcr80bc9g574burspcb.apps.googleusercontent.com"
	clientSecret := "HDjwGCahvYKTRwhpO-eSw9RU"
	oauthConfig := &oauth2.Config{
		ClientID:     clientId,
		ClientSecret: clientSecret,
		Scopes:       []string{"https://www.googleapis.com/auth/userinfo.email"},
		Endpoint:     google.Endpoint,
		RedirectURL:  "http://localhost:9999/store_code",
	}
	// State is used to prevent CSRF attacks.
	stateBytes := make([]byte, 64)
	rand.Read(stateBytes)
	state := base64.StdEncoding.EncodeToString(stateBytes)

	url := oauthConfig.AuthCodeURL(state, oauth2.AccessTypeOffline)

	fmt.Printf("Visit the URL for the auth dialog: %v\n\n", url)

	h := &handler{
		state: state,
		c:     make(chan string),
	}

	s := &http.Server{
		Addr:    ":9999",
		Handler: h,
	}
	l, err := net.Listen("tcp", ":9999")
	if err != nil {
		panic(err)
	}

	go s.Serve(l)
	code := <-h.c
	l.Close()
	panic(code)
}

type handler struct {
	state string
	c     chan string
}

func (h *handler) ServeHTTP(w http.ResponseWriter, r *http.Request) {
	if r.URL.Path != "/store_code" {
		return
	}

	if err := r.ParseForm(); err != nil {
		w.Write([]byte(fmt.Sprintf("%v", err)))
		panic(err)
	}
	state := r.Form["state"][0]
	if state != h.state {
		panic("CSRF attack detected!!!!!! Panic! Everybody panic!!!!")
	}

	// TODO(azani): Detect error.
	h.c <- r.Form["code"][0]
}
