package app

import (
	"fmt"
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
)

func gmAssetFixture(t *testing.T) (*server, *player, func(string) string) {
	t.Helper()
	s, v, send := gmFixture(t)
	l := &v.login
	world, err := game.NewWorld(s.cfg.data, game.Capacity{Connections: 1, Pets: 3, NPCs: 1, Items: 8, Objects: 4, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	s.world, v.world = world, world
	presence, ok := world.Enter(s.links[0].entry.ID, v.lock.Key, l)
	if !ok {
		t.Fatal("enter")
	}
	v.presence = presence
	return s, v, send
}

func TestGMExchangePet(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	l := &v.login
	v.limits.BankPets, l.State.MaxPoolPetHaveLimit = 2, 2
	l.State.PetSequences = [5]int32{77, 12, 90}
	old := &character.Pet{Fields: [73]int32{0: 3, 8: 1}}
	next := &character.Pet{Fields: [73]int32{0: 3, 8: 2, 42: 5, 46: 30}}
	v.petEat[0] = 145
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: old, 1: {Fields: [73]int32{0: 3}}}
		l.BankPets = map[int]*character.Pet{1: next}
		return true
	}) {
		t.Fatal("setup")
	}
	for _, args := range []string{"0 2", "5 1", "0 -1", "1 0 more"} {
		if !strings.Contains(send("[exchangepet "+args+"]"), "failed") {
			t.Fatal(args)
		}
	}
	v.walk.riding, l.State.DefaultPet = true, 0
	if !strings.Contains(send("[exchangepet 0 1]"), "rejected") {
		t.Fatal("riding")
	}
	v.walk.riding = false
	next.Fields[8] = -1
	if !strings.Contains(send("[exchangepet 0 1]"), "rejected") || l.Pets[0] != old || l.BankPets[1] != next || old.Fields[46] != 0 || v.petEat[0] != 145 || l.State.PetSequences[0] != 77 {
		t.Fatal("rollback")
	}
	next.Fields[8] = 2
	got := send("[exchangepet 0 1]")
	if l.Pets[0] != next || l.BankPets[1] != old || old.Fields[46] != 45 || v.petEat[0] != 130 || l.State.PetSequences[0] != 13 || !strings.HasPrefix(got, "IsSy ") || !strings.Contains(got, "AU ") || !strings.HasSuffix(got, Numbers("sA", 0, 5)+textPacket("Zd", "Carried pet slot 0 exchanged with bank slot 1.")) {
		t.Fatal(got)
	}
	got = send("[exchangepet 0 0]")
	if l.Pets[0] != nil || l.BankPets[0] != next || v.petEat[0] != 0 || !strings.HasPrefix(got, textPacket("IsSy 0", "0")+textPacket("AU 0", "0")) {
		t.Fatal(got)
	}
	send("[exchangepet 2 0]")
	if l.Pets[2] != next || l.BankPets[0] != nil || v.petEat[2] != 130 || l.State.PetSequences[2] != 13 {
		t.Fatal("withdraw")
	}
}

func TestGMExchangeGold(t *testing.T) {
	_, v, send := gmFixture(t)
	a := &v.login.State
	for _, tc := range []struct {
		gold, bank int32
		args       string
		want       int32
	}{
		{100, 200, "80 30", 50}, {100, 20000, "0 20000", 10000}, {5000, 999900, "5000 0", 4900}, {10000, 1000000, "10000 1000000", 10000},
	} {
		a.Gold, a.PoolGold = tc.gold, tc.bank
		got := send("[exchangegold " + tc.args + "]")
		bank := tc.gold + tc.bank - tc.want
		if a.Gold != tc.want || a.PoolGold != bank || got != maskedNumbers("aPc", 0x8000000, tc.want)+textPacket("Zd", fmt.Sprintf("Carried gold: %d. Bank gold: %d.", tc.want, bank)) {
			t.Fatal(tc, got)
		}
	}
	for _, args := range []string{"-1 0", "1 2 3", "2147483648 0", "10001 10001", "0 1000001"} {
		if !strings.Contains(send("[exchangegold "+args+"]"), "failed") || a.Gold != 10000 || a.PoolGold != 1000000 {
			t.Fatal(args)
		}
	}
	a.Gold, a.PoolGold = 2147483647, 2147483647
	if send("[exchangegold 0 0]") != textPacket("Zd", "GM command failed: gold limits or status unavailable.") {
		t.Fatal("overflow")
	}
}

func TestGMExchangeItem(t *testing.T) {
	s, v, send := gmFixture(t)
	l := &v.login
	v.limits.BankItems, l.State.MaxPoolItemHaveLimit = 2, 2
	held := l.Items[8]
	stored := &character.Item{Fields: [79]int32{0: 321, 63: 1}}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Bank = map[int]*character.Item{1: stored}
		return true
	}) {
		t.Fatal("setup")
	}
	got := send("[exchangeitem 8 1]")
	view := inventoryView{s.cfg, l, 100}
	if l.Items[8] != stored || l.Bank[1] != held || got != view.slots(0, 8)+textPacket("Zd", "Carried slot 8 exchanged with bank slot 1.") {
		t.Fatal(got)
	}
	for _, args := range []string{"8 2", "28 1", "-1 1", "8 1 2"} {
		if !strings.Contains(send("[exchangeitem "+args+"]"), "failed") || l.Items[8] != stored || l.Bank[1] != held {
			t.Fatal(args)
		}
	}
	send("[exchangeitem 8 0]")
	send("[exchangeitem 9 0]")
	if l.Items[8] != nil || l.Items[9] != stored || l.Bank[0] != nil {
		t.Fatal("empty slot")
	}
	stored.Fields[16] = 1
	s.cfg.data.Skills = nil
	if !strings.Contains(send("[exchangeitem 9 1]"), "failed") || l.Items[9] != stored || l.Bank[1] != held {
		t.Fatal("rollback")
	}
}
