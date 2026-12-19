package app

import (
	"fmt"
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
)

func TestGMRecovery(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	l := &v.login
	a := &l.State
	pet := &character.Pet{Fields: [73]int32{0: 3, 8: 10, 11: 1000, 12: 1000}}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: pet}
		return true
	}) {
		t.Fatal("setup")
	}
	for _, cmd := range []string{"loyalty 5 1", "loyalty 1 2", "sick 2147483648", "charm 2 3", "heal 0"} {
		if got := send("[" + cmd + "]"); !strings.Contains(got, "failed") {
			t.Fatal(cmd, got)
		}
	}
	if send("[sick -7]") != textPacket("Zd", "Sickness level: -7.") || a.SickLevel != -7 {
		t.Fatal("sick")
	}
	if got := send("[charm 101]"); got != maskedNumbers("aPc", 0x200000, l.Status.Modifiers[2])+maskedNumbers("IsSy 0", 0x8000, pet.Loyalty)+textPacket("Zd", "Charm: 100.") || a.Charm != 100 {
		t.Fatal(got)
	}
	for _, tc := range [][2]int32{{10001, 10000}, {-110000, -110000}, {-110001, -10000}, {900, 900}} {
		got := send(fmt.Sprintf("[loyalty 0 %d]", tc[0]))
		if pet.Fields[51] != tc[1] || got != maskedNumbers("IsSy 0", 0x8000, pet.Loyalty)+textPacket("Zd", fmt.Sprintf("Pet loyalty: %d.", tc[1])) {
			t.Fatal(tc, got)
		}
	}
	a.Injury, a.HP, a.ForcePoint = 50, 1, 1
	a.Vital, a.Magic = 10, 10
	got := send("[heal]")
	if a.Injury != 0 || a.SickLevel != -7 || a.HP != l.Status.Values[0] || a.ForcePoint != l.Status.Values[1] || pet.Fields[9] != pet.Status.Values[0] || pet.Fields[10] != pet.Status.Values[1] || !strings.HasSuffix(got, maskedNumbers("IsSy 0", 0x28, pet.Fields[9], pet.Fields[10])+textPacket("Zd", "Healed character and 1 pets. ok")) {
		t.Fatal(got)
	}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool { l.Pets[1] = new(character.Pet); return true }) {
		t.Fatal("invalid pet setup")
	}
	if got := send("[heal]"); !strings.HasSuffix(got, textPacket("Zd", "Healed character and 1 pets. pet recalculation failed")) {
		t.Fatal(got)
	}
	if got := send("[loyalty 1 50]"); l.Pets[1].Fields[51] != 0 || !strings.Contains(got, "failed") {
		t.Fatal(got)
	}
	a.Penalty, a.Injury = 9, 33
	if got := send("[heal]"); a.Injury != 33 || !strings.Contains(got, "failed") {
		t.Fatal(got)
	}
}

func TestGMFieldLoyalty(t *testing.T) {
	s, _, send := gmAssetFixture(t)
	for _, n := range []int32{1, 6000} {
		p := &character.Pet{Fields: [73]int32{0: 3, 51: n}}
		h, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{0: 1, 1: 4, 3: 40, 4: 30, 5: 1}})
		if !ok || !s.world.Objects.SetAppearance(h, game.Appearance{Pet: p}) {
			t.Fatal("object")
		}
		if got := send("[putpetloyalty]"); p.Fields[51] != max(5000, n) || got != textPacket("Zd", fmt.Sprintf("Updated loyalty for %d field pets.", map[int32]int{1: 1, 6000: 0}[n])) {
			t.Fatal(got)
		}
	}
}
