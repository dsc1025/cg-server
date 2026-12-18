package app

import (
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
	"time"
)

func online(t *testing.T) *session.Entry {
	tab := session.NewTable(6, "", 5)
	e := tab.Attach("peer", 0, false)
	if !e.BeginAuth("a") || !tab.Authenticated(e.ID, true) || !e.Select(1) || !tab.Loaded(e.ID, e.Owner(), true) {
		t.Fatal("online")
	}
	return e
}
func TestRoute(t *testing.T) {
	e := online(t)
	e.OpenWindow(7, 3, 2, 1)
	calls := 0
	r := router{handlers: map[string]handler{
		"watch_window": func(q request) (outcome, []byte) { calls++; return unmatched, nil },
		"party_window": func(q request) (outcome, []byte) {
			calls++
			if q.raw != "xD 0 0 3 7 1  \n" || len(q.fields) != 8 {
				t.Fatal("fields")
			}
			return handled, []byte("ok")
		},
		"guild_window": func(request) (outcome, []byte) { t.Fatal("twice"); return failed, nil },
	}}
	for line, want := range map[string]outcome{"xD 0 0 3 7 1  \n": handled, "Or \n": handled, "unknown \n": unmatched, "zA \n": failed} {
		if got, _ := r.route(e, e.Owner(), []byte(line), time.Time{}); got != want {
			t.Fatal(line, got)
		}
	}
	bad := e.Owner()
	bad.Registration++
	if got, _ := r.route(e, bad, []byte("xD 0 0 3 7 1  \n"), time.Time{}); got != failed || calls != 2 {
		t.Fatal("ownership")
	}
}

func TestLoginFallback(t *testing.T) {
	tab := session.NewTable(7, "", 1)
	first := tab.Attach("a", 0, false)
	second := tab.Attach("b", 0, false)
	busy := tab.Attach("c", 0, false)
	r := router{onlineElsewhere: tab.OnlineElsewhere}
	check := func(e *session.Entry, line, want string) {
		t.Helper()
		status, b := r.route(e, e.Owner(), []byte(line), time.Time{})
		if status != handled || string(b) != want {
			t.Fatal(status, string(b))
		}
	}
	check(busy, "JFVf x\n", "whV 9 busy \n")
	check(first, "JFVf x\n", "whV 9 faild \n")
	check(first, "Gp\n", "")
	first.BeginAuth("user")
	check(first, "Gp\n", "Daj 2 authorization\\Srequired\\n \n")
	tab.Authenticated(first.ID, true)
	first.Select(1)
	tab.Loaded(first.ID, first.Owner(), true)
	second.BeginAuth("user")
	tab.Authenticated(second.ID, true)
	check(second, "emRV 1\n", "hPUd failed locked \n")
	check(first, "emRV 1\n", "hPUd failed Already\\SLogged\\Sin\\n \n")
	tab.Disconnect(first.ID, false)
	if !tab.Locked("user") {
		t.Fatal("pending save lock")
	}
}
