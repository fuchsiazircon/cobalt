package cobalt

import (
  "html/template"
  "net/http"
  "log"
)

var tpl = template.Must(template.ParseGlob("templates/*"))

func init() {
  registerHandler("/", home)
  registerHandler("/list_projects", listProjects)
}

func registerHandler(pattern string, handler func(http.ResponseWriter, *http.Request)) {
  wrapper := func (w http.ResponseWriter, r *http.Request) {
    if r.Method != "GET" {
      http.Error(w, "Method Not Allowed", 405)
      return
    }
    log.Printf("Request is: GET %s, %v", r.URL, r.URL.Query())

    if _, ok := r.URL.Query()["project_id"]; !ok && r.URL.Path != "/list_projects" {
      http.Redirect(w, r, "/list_projects", 302)
      return
    }

    log.Printf("Request is: GET %s, %v", r.URL, r.URL.Query())

    handler(w, r)
  }

  http.HandleFunc(pattern, wrapper)
}

func home(w http.ResponseWriter, r *http.Request) {
  data := struct {} {}
  if err := tpl.ExecuteTemplate(w, "home.html", data); err != nil {
    panic(err)
  }
}

type project struct {
  Id int
  Name string
}

var projects = []project {
  project{Id: 1, Name: "Ledger"},
  project{Id: 2, Name: "Maxwell"},
}

func listProjects(w http.ResponseWriter, r *http.Request) {
  data := struct {
    Projects []project
  }{
    Projects: projects,
  }


  w.Header().Set("Content-Type", "text/html; charset=utf-8")
  if err := tpl.ExecuteTemplate(w, "list_projects.html", data); err != nil {
    panic(err)
  }
}
