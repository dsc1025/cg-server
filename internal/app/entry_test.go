package app

import (
	"bufio"
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

type entryStore struct {
	selectProbe
	fakeWriter
	data        storage.Bundle
	saves       int
	checkpoints []game.Cell
}

func (db *entryStore) SelectCharacter(_ context.Context, k storage.Lock, _ string, _ int32, n int) (storage.Selected, error) {
	db.locked = k
	return storage.Selected{Shortcuts: storage.Shortcuts{-1, -1, -1}, Trial: 8, Lock: k, Bundle: db.data, Limits: storage.Limits{Skills: n, Bag: 28, BankPets: 5, BankItems: 20}}, nil
}
func (db *entryStore) Save(_ context.Context, k storage.Lock, s storage.Snapshot, _ storage.Limits) error {
	if k != db.locked {
		return storage.ErrConflict
	}
	db.data = s.Copy()
	db.saves++
	return nil
}
func (db *entryStore) Checkpoint(_ context.Context, k storage.Lock, s storage.Snapshot, _ storage.Limits) error {
	if k != db.locked {
		return storage.ErrConflict
	}
	b := s.Copy()
	a, err := b.Main.Decode()
	if err != nil {
		return err
	}
	db.checkpoints = append(db.checkpoints, game.Cell{Map: a.MapID, Floor: a.Floor, X: a.X, Y: a.Y})
	return nil
}
func checkEntry(t *testing.T, cfg settings) {
	t.Helper()
	s, p, b := authServer(t, nil)
	s.cfg = cfg
	if err := s.initWorld(); err != nil {
		t.Fatal(err)
	}
	s.itemRoll = func(a, b int) int { return a }
	s.luckRoll = func() uint32 { return 1 }
	c := character.Creation{Name: "旅人", Fields: [12]int32{1, 100002, 15, 15, 5, 5, 3, 2, 4, 0, 0, 6}}
	bundle, err := s.prepareCreation("alice", c, 123, s.itemRoll)
	if err != nil {
		t.Fatal(err)
	}
	db := &entryStore{data: bundle}
	s.saves.db = db
	s.saves.table = s.table
	s.saves.players = make(map[session.ID]*player)
	s.saves.returned = s.returnToSelection
	s.route.handlers["walk"] = s.receiveWalk
	s.route.handlers["warp_event"] = s.receiveWarp
	s.saves.leaving = s.removePlayer
	s.slots = []int{p.entry.ID.Slot}
	s.route.handlers["select"] = s.selectCharacter(db, s.enter)
	s.route.handlers["logout"] = reports(&s.policy, "", s.logout)["logout"]
	e := p.entry
	if !e.BeginAuth("alice") || !s.table.Authenticated(e.ID, true) {
		t.Fatal("auth")
	}
	send := func(line string) {
		t.Helper()
		status, out := s.route.route(e, p.owner, []byte(line), time.Now())
		if status != handled || out != nil {
			t.Fatal(line, status, string(out))
		}
	}
	reader := bufio.NewReader(b)
	read := func(want string) {
		t.Helper()
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(reader, buf); err != nil || string(buf) != want {
			t.Fatal(string(buf), err)
		}
	}
	start := cfg.data.Travel.Points[-1][0]
	loc := resource.Location{Group: int(start[0]), Floor: uint32(start[1])}
	original := cfg.data.Maps[loc]
	bad := *original
	bad.Objects = nil
	cfg.data.Maps[loc] = &bad
	send("emRV 0 a b \n")
	read("hPUd failed load\\Sfailed \n")
	cfg.data.Maps[loc] = original
	if _, ok := s.world.Objects.ByNumber(0); ok || db.unlocked != db.locked || e.Phase() != session.Selecting || len(s.saves.players) != 0 {
		t.Fatal("entry rollback")
	}
	db.unlocked = storage.Lock{}
	sender := character.Key{Account: "offline", Registration: 42}
	for i := 1; i <= 2; i++ {
		send("emRV 0 a b \n")
		read("hPUd successful  \n")
		for _, op := range strings.Fields("PudO GmNM TeD HNP aPc UU jv cNE Sc rU OaHi SkBD aBS nsY gnxd PhdQ MTg Ov Ilz lSZ tq zzd") {
			line, err := reader.ReadString('\n')
			if err != nil || !strings.HasPrefix(line, op+" ") || strings.Contains(line, "%!") {
				t.Fatalf("expected %s got %.200s %v", op, line, err)
			}
		}
		v := s.saves.players[e.ID]
		if s.channelsEnabled() {
			for _, id := range []int32{801, 465, 466} {
				read(textPacket("Zd", cfg.messages[id]))
			}
		}
		read(Numbers("HKSync", -1, 0, -1, -1, -1, -1, -1, -1))
		if v == nil || !e.Owns(p.owner) || p.recipient.Scene.Floor == 0 || v.login.State.LoginCount != int32(i) || v.options != [2]int32{10, 11} || v.login.Items[7] == nil {
			t.Fatal("entry", i)
		}
		if i == 2 {
			e.Last = uint32(time.Now().Unix())
			if !s.advance(p, time.Now()) || s.mailCount != 0 {
				t.Fatal("offline mail")
			}
			read("Mhbt 5 hello 3 \n")
		}
		if i == 1 {
			origin := cell(p)
			for dir := range offsets {
				if !cfg.data.CanStep(loc, int(origin.X), int(origin.Y), dir) {
					continue
				}
				send("zA " + protocol.Number(origin.X) + " " + protocol.Number(origin.Y) + " " + string(rune('a'+dir)) + " " + protocol.Number(256) + " \n")
				break
			}
			next := cell(p)
			if next == origin {
				t.Fatal("no step", origin)
			}
			for _, target := range []game.Cell{origin, next} {
				c := cell(p)
				at := point(c)
				warps := cfg.data.Warps
				old, exists := warps[at]
				warps[at] = point(target)
				status, out := s.route.route(e, p.owner, []byte(Numbers("pg", 10, 1, c.X, c.Y, 8)), time.Now())
				if exists {
					warps[at] = old
				} else {
					delete(warps, at)
				}
				if status != handled || string(out) != Numbers("EZ", 1, 1) || cell(p) != target {
					t.Fatal("warp", status, string(out), cell(p), target)
				}
			}
			drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
			if len(db.checkpoints) != 2 || db.checkpoints[0] != origin || db.checkpoints[1] != next {
				t.Fatal("checkpoints", db.checkpoints, origin, next)
			}
			for seen := 0; seen < 2; {
				line, err := reader.ReadString('\n')
				if err != nil {
					t.Fatal(err)
				}
				if strings.HasPrefix(line, "zzd ") {
					seen++
				}
			}
		}
		if i == 1 {
			v.bundle.SetContact(v.lock.Key, 5, storage.Contact{Key: sender, Name: "离线", Sequence: 1})
		}
		recipient := v.lock.Key
		send("WA\n")
		if e.Phase() != session.Saving {
			t.Fatal("not saving")
		}
		read("HMNy successful  \n")
		if e.Phase() != session.Selecting || p.owner != (character.Key{}) || len(s.saves.players) != 0 || db.saves != i {
			t.Fatal("return")
		}
		if i == 1 && !s.queueMail(recipient, pendingMail{sender: sender, payload: "hello", flags: 3}) {
			t.Fatal("queue")
		}
	}
	db.unlocked = storage.Lock{}
	db.data.Main[0] = storage.Cell{Text: "3", Valid: true}
	send("emRV 0 a b \n")
	read("hPUd failed load\\Sfailed \n")
	if db.unlocked != db.locked || e.Phase() != session.Selecting || len(s.saves.players) > 0 {
		t.Fatal("rejected entry")
	}
}
