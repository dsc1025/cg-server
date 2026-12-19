package app

import (
	"io"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestExitEquipmentSlots(t *testing.T) {
	s, clients := visibilityServer(t)
	s.itemRoll = func(lo, hi int) int { return lo }
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.data.Crafting = &resource.Crafting{}
	p := s.links[0]
	v := s.observer(p)
	pet := &character.Pet{Fields: [73]int32{0: 3, 9: 20, 70: 2}}
	pet.Equipment[1] = &character.Item{Fields: [79]int32{65: 12}}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items = make([]*character.Item, 28)
		l.Items[2] = &character.Item{Fields: [79]int32{65: 20}}
		l.Items[3] = &character.Item{Fields: [79]int32{65: 30}}
		l.Pets = map[int]*character.Pet{2: pet}
		l.State.DefaultPet, l.State.ItemLimit, l.State.HP = 2, 28, 100
		return true
	}) {
		t.Fatal("assets")
	}
	h, code := s.prepareEncounter(p, time.Unix(100, 0))
	if code != 0 {
		t.Fatal(code)
	}
	v.login.Items[2].Fields[65]--
	pet.Equipment[1].Fields[65]--
	view := inventoryView{s.cfg, &v.login, 100}
	record, _ := view.petRecord(pet, 1)
	want := view.slots(0, 2) + textPacket("iKe 2", record)
	if !s.releaseBattle(h) {
		t.Fatal("release")
	}
	clients[0].SetReadDeadline(time.Now().Add(time.Second))
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(clients[0], buf); err != nil || string(buf) != want {
		t.Fatal(err, string(buf), want)
	}
}

func TestBattleEquipmentAssetUpdates(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	l := &v.login
	l.State.ItemLimit = 28
	weapon := &character.Item{Enabled: true, Fields: [79]int32{3: 1, 71: 1}}
	charm := &character.Item{Fields: [79]int32{9: 1, 45: 17, 63: 1}}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Items = make([]*character.Item, 28)
		l.Items[2], l.Items[8] = weapon, charm
		return true
	}) || len(v.presence.Items) != 2 {
		t.Fatal("assets")
	}
	if s.battleEquipmentChange(p, v, -1, 2, 100) || l.Items[2] != weapon || !weapon.Enabled || len(v.presence.Items) != 2 {
		t.Fatal("failed calculation must roll back")
	}
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.data.Crafting = &resource.Crafting{}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Items[9] = &character.Item{Fields: [79]int32{9: 1, 45: 15, 46: 2, 63: 1}}
		return true
	}) || !s.battleEquipmentChange(p, v, -1, 9, 100) || l.Items[9] != nil || len(v.presence.Items) != 2 {
		t.Fatal("magic doll")
	}
	if !s.battleEquipmentChange(p, v, -1, 8, 100) || len(v.presence.Items) != 1 || l.Items[8] != nil {
		t.Fatal("charm")
	}
	h := v.presence.Items[0]
	if !s.battleEquipmentChange(p, v, -1, 2, 100) || len(v.presence.Items) != 0 || l.Items[2] != nil || weapon.Enabled {
		t.Fatal("weapon")
	}
	if _, ok := s.world.Item(h); ok {
		t.Fatal("stale handle")
	}
	want := textPacket("rU", "9|||||||||||||") + textPacket("rU", "8|||||||||||||") + textPacket("rU", "2|||||||||||||") + equipmentStatus(l)
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(clients[0], buf); err != nil || string(buf) != want {
		t.Fatal(err, string(buf), want)
	}
}
