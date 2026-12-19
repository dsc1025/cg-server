package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
	"time"
)

func TestReports(t *testing.T) {
	calls := 0
	r := router{handlers: reports(&session.Policy{KickMacro: true}, "test notice", func(session.ID, character.Key) bool { calls++; return true })}
	e := session.NewTable(8, "", 1).Attach("ip", 0, false)
	send := func(line string) (outcome, string) {
		status, b := r.route(e, e.Owner(), []byte(line), time.Unix(101, 123000))
		return status, string(b)
	}
	for _, line := range []string{"WA\n", "PGXE 1\n", "DE\n", "IPy\n"} {
		if status, b := send(line); status != handled || b != "" || e.Closing {
			t.Fatal(line)
		}
	}
	if status, _ := send("PGX\n"); status != unmatched {
		t.Fatal("truncated")
	}
	send("IPy\x17Z\n")
	if e.Clock.Duration != 61 || e.Clock.Micros != 123 {
		t.Fatal("timing")
	}
	e.BeginAuth("a")
	if _, b := send("WA\n"); b != "HMNy failed Not\\SLogged\\Sin\\n \n" {
		t.Fatal(b)
	}
	e = online(t)
	e.Flags = 1
	if _, b := send("PGXE 1\n"); b != "Zd test\\Snotice \n" {
		t.Fatal(b)
	}
	send("WA\n")
	send("WA\n")
	if calls != 1 || e.Phase() != session.Saving {
		t.Fatal("double save")
	}
}
