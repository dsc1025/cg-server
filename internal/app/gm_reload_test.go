package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
	"testing"
	"time"
)

func checkGMReload(t *testing.T, cfg settings) {
	s, p, _ := authServer(t, nil)
	s.cfg = cfg
	if err := s.initWorld(); err != nil {
		t.Fatal(err)
	}
	s.itemRoll = func(lo, hi int) int { return lo }
	s.luckRoll = func() uint32 { return 1 }
	s.petFactory = character.PetFactory{
		Data: cfg.data, Config: cfg.primary, Identity: character.NewGenerator(1),
		Roll: s.itemRoll, Shuffle: s.itemRoll, WalkInterval: cfg.setup.Numbers["walkinterval"],
	}
	s.registration.debug = map[string]bool{"alice": true}
	creation := character.Creation{Name: "旅人", Fields: [12]int32{1, 100002, 15, 15, 5, 5, 3, 2, 4, 0, 0, 6}}
	bundle, err := s.prepareCreation("alice", creation, 123, s.itemRoll)
	if err != nil {
		t.Fatal(err)
	}
	e := p.entry
	s.slots = []int{e.ID.Slot}
	s.saves.players = make(map[session.ID]*player)
	s.saves.table, s.saves.returned, s.saves.leaving = s.table, s.returnToSelection, s.removePlayer
	db := &entryStore{data: bundle}
	s.saves.db = db
	s.route.handlers["chat"] = s.receiveChat
	s.route.handlers["bank_page"] = s.receiveBankPage
	s.route.handlers["bank_window"] = s.receiveBankWindow
	if !e.BeginAuth("alice") || !s.table.Authenticated(e.ID, true) {
		t.Fatal("auth")
	}
	enter := func() *player {
		t.Helper()
		if !e.Select(0) {
			t.Fatal("select")
		}
		db.locked = storage.Lock{Key: e.Owner(), LoginTime: int32(time.Now().Unix())}
		selected := storage.Selected{Trial: 8, Lock: db.locked, Bundle: db.data, Limits: storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}}
		if !s.enter(p, selected, [2]int32{}) {
			t.Fatal("entry")
		}
		return s.saves.players[e.ID]
	}
	v := enter()
	if v.login.State.Debugger == 0 {
		t.Fatal("debugger creation")
	}
	route := func(line string) string {
		t.Helper()
		status, out := s.route.route(e, p.owner, []byte(line), time.Now())
		if status != handled || len(out) == 0 || strings.Contains(string(out), "%!") {
			t.Fatal(line, status, string(out))
		}
		return string(out)
	}
	a := &v.login.State
	xy := protocol.Number(a.X) + " " + protocol.Number(a.Y)
	for _, cmd := range []string{"gold 500", "lvup 12", "additem 100", "makepet 1"} {
		out := route("uSr " + xy + " " + protocol.Escape("P|["+cmd+"]") + " 0 3 0 \n")
		if strings.Contains(out, "failed") {
			t.Fatal(cmd, out)
		}
	}
	if v.login.Items[8] == nil || v.login.Pets[0] == nil {
		t.Fatal("item or pet not granted")
	}
	uuid := v.login.Pets[0].UUID
	route(Numbers("rh", 0))
	for _, transfer := range []string{"G|20", "I|8|100", "P|0|100"} {
		route("xD " + xy + " " + protocol.Number(339) + " " + protocol.Number(int32(v.presence.Object.Number())) + " 0 " + transfer + " \n")
	}
	if !s.logout(e.ID, p.owner) {
		t.Fatal("logout")
	}
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
	if db.saves != 1 || e.Phase() != session.Selecting {
		t.Fatal("save")
	}
	v = enter()
	l := &v.login
	if l.State.Debugger == 0 || l.State.Gold != 480 || l.State.PoolGold != 20 || l.State.LevelUpPoint != 12 ||
		l.Items[8] != nil || l.Bank[0] == nil || l.Bank[0].Fields[0] != 100 || l.Pets[0] != nil ||
		l.BankPets[0] == nil || l.BankPets[0].UUID != uuid || uuid == "" {
		t.Fatal("reload", l.State.Gold, l.State.PoolGold, l.State.LevelUpPoint, len(l.Bank), len(l.BankPets))
	}
}
