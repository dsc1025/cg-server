package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestLotterySlotReload(t *testing.T) {
	key, limits, b := fixture()
	b.Main[0], b.Items[0][93] = value(1), value(8)
	s := Selected{Lock: Lock{Key: key}, Bundle: b, Limits: limits}
	l, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	ticket := &character.Item{Fields: [79]int32{0: 123, 70: 1, 71: 5, 72: 1}}
	ticket.Text[2], ticket.Text[3], ticket.Text[7] = "乙甲乙丙丁", string([]byte{2, 1, 2, 3, 4, 2}), "IuLI"
	reward := &character.Item{Fields: [79]int32{0: 0x4c90, 9: 1}, Text: [13]string{2: "乙甲乙丙丁乙"}}
	for _, item := range []*character.Item{ticket, reward} {
		l.Items[8] = item
		snap, err := s.Bundle.LoginSnapshot(key, l, l.State, [5]int32{})
		if err != nil {
			t.Fatal(err)
		}
		s.Bundle = snap.Copy()
		l, err = s.DecodeLogin()
		if err != nil {
			t.Fatal(err)
		}
		got := l.Items[8]
		if len(s.Bundle.Items) != len(b.Items) || got == nil || got.Fields != item.Fields || got.Text != item.Text {
			t.Fatal("lottery slot", got)
		}
	}
}

func TestBankPetEquipmentReload(t *testing.T) {
	key, limits, b := fixture()
	b.Main[0], b.Main[64] = value(1), value(1)
	limits.BankPets = 10
	b.Pets[1][101], b.Items[3][93] = value(9), value(2590)
	b.Pets[0][104], b.Pets[1][104] = Cell{"carried", true}, Cell{"bank", true}
	b.Items[2][0], b.Items[3][0] = value(901), value(902)
	s := Selected{Lock: Lock{Key: key}, Bundle: b, Limits: limits}
	l, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	l.State.MaxPoolPetHaveLimit = 10
	if !l.BankPet(character.BankSlot{Slot: 1}, character.BankSlot{Bank: true, Slot: 9}) {
		t.Fatal("exchange")
	}
	snap, err := b.LoginSnapshot(key, l, l.State, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	for _, pool := range []int{20, 25} {
		for _, duplicate := range []bool{false, true} {
			s.Bundle = snap.Copy()
			for _, row := range s.Bundle.Items {
				if row[90] == value(pool) {
					if duplicate {
						s.Bundle.Items = append(s.Bundle.Items, row)
					} else {
						row[93] = value(pool*100 + 5)
					}
					break
				}
			}
			if _, err := s.DecodeLogin(); err != ErrConflict {
				t.Fatal(pool, duplicate, err)
			}
		}
	}
	s.Bundle = snap.Copy()
	got, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	if got.Pets[1].UUID != "bank" || got.Pets[1].Equipment[0].Fields[0] != 902 ||
		got.BankPets[9].UUID != "carried" || got.BankPets[9].Equipment[4].Fields[0] != 901 {
		t.Fatal("equipment detached from owner")
	}
}

func TestInventoryAndPetSwapSnapshot(t *testing.T) {
	key, limits, b := fixture()
	b.Main[0], b.Main[64] = value(1), value(1)
	b.Items[0][93], b.Items[0][9], b.Items[0][10], b.Items[0][63] = value(8), value(8), value(10), value(1)
	b.Pets[0][0], b.Pets[0][104] = value(3), Cell{"uuid", true}
	b.Items[2][0], b.Items[3][0] = value(901), value(902)
	s := Selected{Lock: Lock{Key: key}, Bundle: b, Limits: limits}
	l, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	if !l.SwapPets(1, 3) || !l.MoveInventory(8, 12, 3, nil, false).Changed {
		t.Fatal("move")
	}
	snap, err := b.LoginSnapshot(key, l, l.State, [5]int32{3: 19})
	if err != nil {
		t.Fatal(err)
	}
	s.Bundle = snap.Copy()
	got, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	if got.Pets[1] != nil || got.Pets[3].UUID != "uuid" || got.Pets[3].Equipment[4].Fields[0] != 901 || got.BankPets[2].Equipment[0].Fields[0] != 902 || got.Pets[3].Fields[46] != 19 {
		t.Fatal("pet or equipment lost")
	}
	if got.Items[8].Fields[9] != 5 || got.Items[12].Fields[9] != 3 || got.Items[12].Text != got.Items[8].Text || b.Items[0][9] != value(8) {
		t.Fatal("item quantity or text")
	}
	if !got.MoveInventory(12, 8, -1, nil, false).Changed {
		t.Fatal("merge")
	}
	merged, err := s.Bundle.LoginSnapshot(key, got, got.State, [5]int32{})
	if err != nil || len(merged.Copy().Items) != len(b.Items) {
		t.Fatal("merged row retained", err)
	}
}
