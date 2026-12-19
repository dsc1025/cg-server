package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestGMItemGrant(t *testing.T) {
	s, v, send := gmFixture(t)
	l := &v.login
	s.cfg.messages[1212] = "received %s"
	s.itemRoll = func(lo, hi int) int { return lo }
	s.cfg.data.Items = &resource.Items{
		Index: map[int32]int{42: 0},
		Templates: []resource.Template{{
			Fields: [79]int32{0: 42, 3: 30, 9: 1, 10: 20, 59: 100},
			Text:   [13]string{"unknown", "reward"},
		}},
	}
	l.State.ItemLimit = 11
	if out := send("[additem 42]"); !strings.HasSuffix(out, textPacket("Zd", "Granted 1 of 1 items (ID 42).")) || l.Items[9] == nil || l.Items[9].Fields[9] != 1 {
		t.Fatal(out)
	}
	if out := send("[additemmax 3 42]"); !strings.HasSuffix(out, textPacket("Zd", "Granted 1 of 3 full stacks (ID 42).")) || l.Items[10] == nil || l.Items[10].Fields[9] != 20 {
		t.Fatal(out)
	}
	if send("[additem 42]") != textPacket("Zd", "Granted 0 of 1 items (ID 42).") || len(v.presence.Items) != 3 {
		t.Fatal("full bag")
	}
	v.limits.BankItems, l.State.MaxPoolItemHaveLimit = 5, 5
	l.Bank = map[int]*character.Item{4: {Text: [13]string{"stored"}}}
	if !strings.Contains(send("[iteminfo]"), "9:reward") || !strings.Contains(send("[pooliteminfo]"), "4:stored") {
		t.Fatal("listing")
	}
}

func TestGMPetGrant(t *testing.T) {
	for _, command := range []string{"[makepet 42]", "[makerandpet]"} {
		s, v, send := gmFixture(t)
		s.itemRoll = func(lo, hi int) int { return lo }
		s.cfg.data.Enemies = &resource.Enemies{
			Last:    map[int32]int{42: 0},
			Enemies: []resource.Enemy{{Fields: [46]int32{0: 42, 2: 1, 3: 1}}},
			Bases:   []resource.EnemyBase{{Name: "bird", Fields: [45]int32{0: 99, 1: 10, 2: 3, 4: 20, 5: 20, 6: 20, 7: 20, 8: 20, 28: 5}}},
		}
		s.petFactory = character.PetFactory{Data: s.cfg.data, Roll: s.itemRoll, Shuffle: s.itemRoll, Identity: character.NewGenerator(1)}
		if send("[makepet 77]") != textPacket("Zd", "GM command failed: pet not created.") || len(v.login.Pets) != 0 {
			t.Fatal("invalid enemy")
		}
		out := send(command)
		pet := v.login.Pets[0]
		if pet == nil || pet.Text[3] != v.login.State.CDKey || pet.Fields[48] != v.login.State.Registration || pet.UUID == "" ||
			len(v.presence.Pets) != 1 || !strings.Contains(out, "IsSy") {
			t.Fatal(command, out, pet)
		}
		owned, ok := s.world.Pet(v.presence.Pets[0])
		if !ok || owned.Pet != pet || owned.Owner != v.presence.Actor || owned.Slot != 0 {
			t.Fatal("ownership")
		}
		if command == "[makerandpet]" && !strings.HasSuffix(out, textPacket("Zd", "Added 1 of 5 pets. partial pet grant.")) {
			t.Fatal(out)
		}
		if send("[makepet 42]") != textPacket("Zd", "GM command failed: pet not created.") || len(v.login.Pets) != 1 {
			t.Fatal("pool exhaustion")
		}
	}
}
