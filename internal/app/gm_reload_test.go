package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

func checkGMReload(t *testing.T, cfg settings) {
	s, p, client := authServer(t, nil)
	go io.Copy(io.Discard, client)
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
	s.registration.debug = []string{"alice"}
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
	t.Run("NPCEventReload", func(t *testing.T) {
		grant := func() {
			r := eventRun{server: s, p: p, v: v, now: time.Now()}
			r.execute(&eventScript{lines: []string{"block EndEvent31==0", "GivePet1", "GiveLeak1Item100,1", "AddGold5", "EndEvent31=1"}}, 0)
		}
		grant()
		if v.login.Pets[0] == nil || v.login.Items[8] == nil || v.login.State.Gold != 485 {
			t.Fatal("reward")
		}
		id := v.login.Pets[0].UUID
		if !s.logout(e.ID, p.owner) {
			t.Fatal("logout")
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		v = enter()
		grant()
		if id == "" || v.login.Pets[0] == nil || v.login.Pets[0].UUID != id || v.login.Pets[1] != nil ||
			v.login.Items[8] == nil || v.login.Items[9] != nil || v.login.State.Gold != 485 {
			t.Fatal("duplicate or missing reward")
		}
	})
	t.Run("PetMailReload", func(t *testing.T) {
		s.route.handlers["pet_mail"] = s.receivePetMail
		if v.login.Pets[0] == nil || v.login.Items[8] == nil {
			r := eventRun{server: s, p: p, v: v, now: time.Now()}
			r.execute(&eventScript{lines: []string{"block", "GivePet1", "GiveLeak1Item100,1"}}, 0)
		}
		pet, item := v.login.Pets[0], v.login.Items[8]
		if pet == nil || item == nil {
			t.Fatal("assets")
		}
		originalSkill := pet.Skills[0]
		pet.Skills[0] = 8900
		item.Fields[54] = 1
		v.bundle.SetContact(v.lock.Key, 0, storage.Contact{Key: character.Key{Account: "absent", Registration: 10}, Name: "离线", Sequence: 1})
		var petID game.Handle[game.OwnedPet]
		var itemID game.Handle[game.OwnedItem]
		for _, h := range v.presence.Pets {
			if x, ok := s.world.Pet(h); ok && x.Pet == pet {
				petID = h
			}
		}
		for _, h := range v.presence.Items {
			if x, ok := s.world.Item(h); ok && x.Item == item {
				itemID = h
			}
		}
		at := time.Now()
		status, out := s.route.route(e, p.owner, []byte("rMsv 0 0 8 hello 0 \n"), at)
		if status != handled || len(out) == 0 || len(s.petMail) != 1 {
			t.Fatal("dispatch", status, string(out))
		}
		h := s.petMail[0].object
		reload := func() {
			t.Helper()
			if !s.logout(e.ID, p.owner) {
				t.Fatal("logout")
			}
			drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
			v = enter()
		}
		reload()
		if v.login.Pets[0] != nil || v.login.Items[8] != nil || s.world.MailAttachment(h) != item || s.world.Objects.Appearance(h).Pet != pet {
			t.Fatal("duplicate in transit")
		}
		for _, seconds := range []int{5, 6, 11} {
			if err := s.tickPetMail(game.Tick{Wall: at.Add(time.Duration(seconds) * time.Second)}); err != nil {
				t.Fatal(err)
			}
		}
		if v.login.Items[8] != item || pet.Fields[56] != 6 || s.world.TransferMailAttachment(h, v.presence, &v.login, 9, true, func() bool { return true }) {
			t.Fatal("return", pet.Fields[56])
		}
		if x, ok := s.world.Item(itemID); !ok || x.Owner != v.presence.Actor || x.Item != item {
			t.Fatal("item handle")
		}
		if _, ok := s.world.PickAsset(v.presence, &v.login, h, 0, func() bool { return true }); !ok {
			t.Fatal("pickup")
		}
		if x, ok := s.world.Pet(petID); !ok || x.Owner != v.presence.Actor || x.Pet != pet {
			t.Fatal("pet handle")
		}
		pet.Skills[0] = originalSkill
		if err := s.tickPetMail(game.Tick{Wall: at.Add(time.Minute)}); err != nil || len(s.petMail) != 0 {
			t.Fatal("stale watch")
		}
		reload()
		if v.login.Pets[0] == nil || v.login.Pets[0].UUID != pet.UUID || v.login.Pets[1] != nil || v.login.Items[8] == nil || v.login.Items[9] != nil {
			t.Fatal("saved return")
		}
	})
	t.Run("DebuggerRelog", func(t *testing.T) {
		relog := func() {
			t.Helper()
			if !s.logout(e.ID, p.owner) {
				t.Fatal("logout")
			}
			drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
			v = enter()
		}
		send := func(cmd string) string {
			a := &v.login.State
			return route("uSr " + protocol.Number(a.X) + " " + protocol.Number(a.Y) + " " + protocol.Escape("P|["+cmd+"]") + " 0 3 0 \n")
		}
		level := v.login.State.Level
		send("deldebug alice")
		if s.registration.isDebugger("alice") || v.login.State.Debugger == 0 {
			t.Fatal("list change should apply on next login")
		}
		relog()
		if v.login.State.Debugger != 0 || send("level 21") != textPacket("Zd", "GM command denied.") || v.login.State.Level != level {
			t.Fatal("removed debugger retained access")
		}
		s.registration.debug = []string{"alice"}
		relog()
		send("level 21")
		if v.login.State.Debugger != 1 || v.login.State.Level != 21 {
			t.Fatal("existing character did not gain debugger access")
		}
	})
}
