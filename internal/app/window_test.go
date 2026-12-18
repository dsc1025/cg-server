package app

import (
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
	"time"
)

func TestWindow(t *testing.T) {
	e := online(t)
	calls := 0
	r := router{handlers: map[string]handler{"party_window": func(request) (outcome, []byte) { calls++; return handled, nil }}}
	send := func(line string) { r.route(e, e.Owner(), []byte(line), time.Time{}) }
	confirm := "xD 0 0 3 7 1 \n"
	e.OpenWindow(7, 3, 2, 1)
	send("xD 0 0 3 7 2\n")
	send(confirm)
	e.OpenWindow(7, 3, 2, 1)
	e.ChangeScene(session.Scene{Floor: 2})
	send(confirm)
	e.OpenWindow(7, 3, 2, 1)
	send("xD 0 0 3 8 1\n")
	send("xD 0 0 3 7 4\n")
	send("xD 0\n")
	if calls != 0 {
		t.Fatal("stale window")
	}
	send(confirm)
	send(confirm)
	if calls != 1 {
		t.Fatal(calls)
	}
}
