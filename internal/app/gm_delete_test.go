package app

import (
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func TestGMDeleteItems(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	l := &v.login
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.State.ItemLimit = 48
		l.Items = append(l.Items, make([]*character.Item, 20)...)
		l.Items[7], l.Items[9], l.Items[28] = new(character.Item), new(character.Item), new(character.Item)
		return true
	}) {
		t.Fatal("setup")
	}
	for _, cmd := range []string{"7", "48", "8 x", "-1", "all x"} {
		if send("[delitem "+cmd+"]") != textPacket("Zd", "GM command failed: invalid backpack slot.") {
			t.Fatal(cmd)
		}
	}
	view := inventoryView{s.cfg, l, 100}
	if got := send("[delitem 8]"); got != view.slots(0, 8)+textPacket("Zd", "Removed 1 item stacks.") || l.Items[8] != nil {
		t.Fatal(got)
	}
	if got := send("[delitem 8]"); got != textPacket("Zd", "GM command failed: empty backpack slot.") {
		t.Fatal(got)
	}
	if got := send("[delitem all]"); got != view.slots(0, 9)+textPacket("Zd", "Removed 2 item stacks.") || l.Items[7] == nil || l.Items[9] != nil || l.Items[28] != nil || len(v.presence.Items) != 1 {
		t.Fatal(got)
	}
	if got := send("[delitem all]"); got != textPacket("Zd", "Removed 0 item stacks.") {
		t.Fatal(got)
	}
}

func TestGMDeletePets(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	s.cfg.messages[1855], s.cfg.messages[1856] = "removed %s", "invalid"
	l := &v.login
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: {Text: [5]string{"小龙"}}, 1: {Fields: [73]int32{56: 2}}}
		l.State.MaxPoolPetHaveLimit = 1
		l.BankPets = map[int]*character.Pet{0: {}}
		l.State.DefaultPet = 0
		return true
	}) {
		t.Fatal("setup")
	}
	if send("[delpet 5]") != textPacket("Zd", "invalid")+textPacket("Zd", "usage: delpet all or index(0-4)") {
		t.Fatal("usage")
	}
	v.petEat[0] = 150
	l.State.OtherFlags |= 0x40
	if got := send("[delpet 0]"); got != textPacket("Zd", "deleted=0 skipped=1 (pet unavailable)") || l.Pets[0] == nil {
		t.Fatal(got)
	}
	l.State.OtherFlags &^= 0x40
	got := send("[delpet all]")
	if got != textPacket("Zd", "removed 小龙")+textPacket("IsSy 0", "0")+textPacket("AU 0", "0")+textPacket("Zd", "deleted=1 skipped=1 (pet unavailable)") || l.Pets[0] != nil || l.Pets[1] == nil || l.BankPets[0] == nil || v.petEat[0] != 0 || l.State.DefaultPet != -1 || len(v.presence.Pets) != 2 {
		t.Fatal(got)
	}
	l.Pets[1].Fields[56] = 0
	if got := send("[delpet 1]"); !strings.HasSuffix(got, textPacket("AU 1", "0")) || send("[delpet 1]") != "" || len(v.presence.Pets) != 1 {
		t.Fatal(got)
	}
}
