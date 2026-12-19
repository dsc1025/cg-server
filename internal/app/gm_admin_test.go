package app

import (
	"log"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
)

func TestGMGuildRent(t *testing.T) {
	s, v, send := gmFixture(t)
	s.cfg.messages[1870] = "rent %d"
	v.login.State.GuildID = 3
	if got := send("[tax 42]"); got != textPacket("Zd", "GM command failed: guild not found.") {
		t.Fatal(got)
	}
	s.guilds = storage.GuildRegistry{3: {ID: 3, Mark: 42}, 4: {ID: 4, Mark: 10}}
	for _, arg := range []string{"2147483648", "1 2", "-2147483649", ""} {
		if got := send("[tax " + arg + "]"); got != textPacket("Zd", "GM command failed: invalid rent amount.") || s.guilds[3].Mark != 42 {
			t.Fatal(got)
		}
	}
	if got := send("[tax -123]"); got != textPacket("Zd", "rent -123") || s.guilds[3].Mark != -123 || s.guilds[4].Mark != 10 {
		t.Fatal(got)
	}
}

func TestGMAllLogout(t *testing.T) {
	s, v, send := gmFixture(t)
	p, f := newPersistenceTest(t, 3)
	s.saves.table, s.saves.queue, s.saves.db = s.table, p.queue, f
	s.slots = []int{0, 1, 2, 10}
	peer := s.links[1]
	u := s.observer(peer)
	u.bundle.Main[265] = storage.Cell{Text: "b", Valid: true}
	u.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	u.login.State.Gold = 37
	if got := send("[alllogout]"); got != textPacket("Zd", "Logout submitted: 1/2.") || peer.entry.Phase() != session.Saving || s.observer(s.links[0]) != v || s.observer(s.links[2]) == nil {
		t.Fatal(got, peer.entry.Phase())
	}
	if got := send("[alllogout]"); got != textPacket("Zd", "Logout submitted: 0/1.") {
		t.Fatal(got)
	}
	drainUntil(t, p.queue, func() bool { return len(p.queue.pending) == 0 })
	if len(f.calls) != 1 || <-f.calls != -37 || peer.entry.Phase() == session.Saving {
		t.Fatal("snapshot")
	}
}

func TestGMPetMailLogging(t *testing.T) {
	s, _, send := gmFixture(t)
	var logs strings.Builder
	s.cfg.events = eventLog{logger: log.New(&logs, "", 0)}
	pet := &character.Pet{Fields: [73]int32{0: 3, 40: 5000, 48: 7, 56: 4, 58: 350}, Text: [5]string{"邮差"}}
	h, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{0: 1, 1: 17, 3: 40, 4: 30, 5: 1}})
	if !ok || !s.world.Objects.SetAppearance(h, game.Appearance{Pet: pet}) {
		t.Fatal("mail setup")
	}
	s.petMail = []petDelivery{{object: h}}
	scan := func(sec int64) {
		at := time.Unix(sec, 0)
		s.petMail[0].last = at
		if err := s.tickPetMail(game.Tick{Game: at}); err != nil {
			t.Fatal(err)
		}
	}
	if got := send("[petlogflg on]"); got != textPacket("Zd", "Pet mail logging on") {
		t.Fatal(got)
	}
	scan(370)
	scan(670)
	if strings.Contains(logs.String(), "PetMail number=") {
		t.Fatal("early scan")
	}
	scan(671)
	if !strings.Contains(logs.String(), "PetMail number=17 name=邮差 registration=7 mode=4 idle=350 interval=5000 watch=1") {
		t.Fatal(logs.String())
	}
	if got := send("[petlogflg ON]"); !strings.Contains(got, "failed") || !s.petLogEnabled {
		t.Fatal(got)
	}
	send("[petlogflg off]")
	scan(972)
	if strings.Count(logs.String(), "PetMail number=") != 1 {
		t.Fatal("disabled")
	}
	pet.Fields[40] = 6000
	scan(1273)
	if strings.Count(logs.String(), "PetMail number=") != 2 {
		t.Fatal("invalid interval")
	}
}
