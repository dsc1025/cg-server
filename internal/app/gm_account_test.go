package app

import (
	"context"
	"log"
	"strings"
	"testing"
	"time"
)

type gmProbe struct {
	versionProbe
	lookupProbe
	moveProbe
}

func TestGMAccountQueue(t *testing.T) {
	s, v, send := gmFixture(t)
	var audit strings.Builder
	s.cfg.events = eventLog{logger: log.New(&audit, "", 0)}
	db := &gmProbe{}
	s.gmStore = db
	q := testOrdered(t, 8)
	s.saves.queue = q
	for _, cmd := range []string{"settrial 8", "setversion 7", "verup 4 secret123", "resetverupkey secret456", "changeisaoid other new", "cdkeysearch other", "isaosearch other", "movechar source 1 target"} {
		reply := send("[" + cmd + "]")
		if reply != "" && reply != textPacket("Zd", "queued") {
			t.Fatal(cmd, reply)
		}
		drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	}
	if db.versionProbe.calls != 4 || db.lookupProbe.calls != 3 || db.moveProbe.calls != 1 || strings.Contains(audit.String(), "secret") ||
		!strings.Contains(audit.String(), "command=verup job=") {
		t.Fatal(db, audit.String())
	}
	v.login.State.Debugger = 0
	if send("[settrial 1]") != textPacket("Zd", "GM command denied.") || len(q.pending) != 0 {
		t.Fatal("revoked debugger")
	}
}

func TestGMAccountRevocation(t *testing.T) {
	for _, reuse := range []bool{false, true} {
		s, p, _ := setupActor(t)
		db := new(versionProbe)
		q := s.saves.queue
		var audit strings.Builder
		s.cfg.events = eventLog{logger: log.New(&audit, "", 0)}
		if q.submit(orderedJob{kind: jobLIST, key: p.owner, work: func(context.Context) error { return nil }}) == nil {
			t.Fatal("barrier")
		}
		if s.versionTask(db, p.entry, true, "settrial", []string{"7"}, time.Now()) != "queued" {
			t.Fatal("queue")
		}
		if reuse {
			id := p.entry.ID
			if !p.entry.Logout() || !s.table.Saved(id, p.owner, true) || !s.table.Release(id) {
				t.Fatal("logout")
			}
			e := s.table.Attach("new", 0, false)
			if e.ID.Slot != id.Slot || e.ID.Serial == id.Serial {
				t.Fatal("reuse")
			}
			s.links[e.ID.Slot] = &link{entry: e}
		} else {
			s.saves.players[p.entry.ID].login.State.Debugger = 0
		}
		drainUntil(t, q, func() bool { return len(q.pending) == 0 })
		if db.calls != 0 || p.peer.Pending() != 0 || !strings.Contains(audit.String(), "current=false") {
			t.Fatal(db.calls, audit.String())
		}
	}
}

func TestGMReservedAccount(t *testing.T) {
	s, p, _ := authServer(t, nil)
	s.registration.debug = map[string]bool{"ADMIN": true}
	if _, reply := s.register(p, []byte("RegisterAccount ADMIN 123456 \n")); !strings.HasPrefix(string(reply), "RegisterAccountResult duplicate ") {
		t.Fatal(string(reply))
	}
}
