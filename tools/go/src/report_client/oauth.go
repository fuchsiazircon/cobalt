// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

package report_client

import (
	"encoding/base64"
	"encoding/json"
	"fmt"
	"github.com/golang/glog"
	"golang.org/x/net/context"
	"golang.org/x/oauth2"
	"golang.org/x/oauth2/google"
	"math/rand"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"time"
)

const (
	// TODO(azani): Remove.
	clientId                = "765057533134-k4a7jrpqcmvq0tcr80bc9g574burspcb.apps.googleusercontent.com"
	clientSecret            = "HDjwGCahvYKTRwhpO-eSw9RU"
	refreshTokenPathEnv     = "COBALT_REPORT_CLIENT_OAUTH_TOKEN_FILE"
	refreshTokenPathDefault = ".cobalt_report_client_oauth_token_file"
)

func getTokenSource(ctx context.Context, c *oauth2.Config) oauth2.TokenSource {
	r := getRefreshToken(ctx, c)
	s := c.TokenSource(ctx, r)
	return jwtSource{s: s}
}

func getOauthConfig() *oauth2.Config {
	return &oauth2.Config{
		ClientID:     clientId,
		ClientSecret: clientSecret,
		//Scopes:      []string{"https://www.googleapis.com/auth/userinfo.email"},
		Scopes:      []string{"email"},
		Endpoint:    google.Endpoint,
		RedirectURL: "http://localhost:9999/store_code",
	}
}

func getRefreshTokenFromFile() *oauth2.Token {
	f, err := os.Open(getRefreshTokenFilePath())
	if err != nil {
		return nil
	}
	defer f.Close()
	d := json.NewDecoder(f)
	var t oauth2.Token
	if err := d.Decode(&t); err != nil {
		glog.Fatal(err)
	}
	return &t
}

func getRefreshToken(ctx context.Context, c *oauth2.Config) *oauth2.Token {
	t := getRefreshTokenFromFile()
	if t != nil {
		// Force the bearer token to expire immediately.
		t.Expiry = time.Unix(0, 0)
		return t
	}

	code := getCodeFromServer(c)
	t = getRefreshTokenFromCode(ctx, c, code)

	f, err := os.OpenFile(getRefreshTokenFilePath(), os.O_RDWR|os.O_CREATE, 0600)
	if err != nil {
		glog.Fatal(err)
	}
	defer f.Close()
	e := json.NewEncoder(f)
	e.Encode(t)
	return t
}

func getRefreshTokenFilePath() (path string) {
	path = os.Getenv(refreshTokenPathEnv)
	if len(path) > 0 {
		return path
	}

	return filepath.Join(os.Getenv("HOME"), refreshTokenPathDefault)
}

func getRefreshTokenFromCode(ctx context.Context, c *oauth2.Config, code string) *oauth2.Token {
	t, err := c.Exchange(context.TODO(), code)
	if err != nil {
		glog.Fatal(err)
	}
	return t
}

func getCodeFromServer(c *oauth2.Config) string {
	// State is used to prevent CSRF attacks.
	stateBytes := make([]byte, 64)
	rand.Read(stateBytes)
	state := base64.StdEncoding.EncodeToString(stateBytes)

	url := c.AuthCodeURL(state, oauth2.AccessTypeOffline)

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
		glog.Fatal(err)
	}

	go s.Serve(l)
	code := <-h.c
	l.Close()
	return code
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
		glog.Fatal(err)
	}
	state := r.Form["state"][0]
	if state != h.state {
		glog.Fatal("CSRF attack detected!!!!!! Panic! Everybody panic!!!!")
	}

	// TODO(azani): Detect error.
	h.c <- r.Form["code"][0]
}

func toJwt(t *oauth2.Token) error {
	if t.Extra("id_token") == nil {
		return fmt.Errorf("No id_token found in Extra. You probably need to set an id scope.")
	}
	t.AccessToken = t.Extra("id_token").(string)
	return nil
}

type jwtSource struct {
	s oauth2.TokenSource
}

func (s jwtSource) Token() (t *oauth2.Token, err error) {
	t, err = s.s.Token()
	if err != nil {
		return nil, err
	}

	err = toJwt(t)
	if err != nil {
		return nil, err
	}

	return t, err
}
