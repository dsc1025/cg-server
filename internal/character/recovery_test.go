package character

import (
	"strings"
	"testing"
)

func TestRecoveryDispatch(t *testing.T) {
	for _, tc := range []struct {
		text string
		mode int
	}{
		{"CM2FP4LP6", 1},
		{"CM2IJ1", 0},
		{"CM2FP4", 2},
		{"SS1", 2},
		{"RR10", -1},
		{"LP1" + strings.Repeat("x", 28), 1},
	} {
		item := Item{}
		item.Text[3] = tc.text
		if !item.ArgumentValid() || item.RecoveryMode() != tc.mode {
			t.Fatal(tc)
		}
	}
	for _, text := range []string{"LP1" + strings.Repeat("x", 29), "CM1\x00LP2"} {
		item := Item{}
		item.Text[3] = text
		effect, reason := item.RecoveryValues(nil, "", func(int, int) int {
			t.Fatal("invalid text consumed a draw")
			return 0
		})
		if item.ArgumentValid() || item.RecoveryMode() != -1 || reason != -1 || effect != (Recovery{}) {
			t.Fatal(text, effect, reason)
		}
	}
}

func TestRecoveryDrawOrder(t *testing.T) {
	item := Item{}
	item.Text[3] = "CM30FP20RR5LP10IJ1SS2"
	bounds := [][2]int{{4, 11}, {18, 22}, {27, 33}}
	draw := 0
	effect, reason := item.RecoveryValues(nil, "", func(lo, hi int) int {
		if draw >= len(bounds) || bounds[draw] != [2]int{lo, hi} {
			t.Fatal(draw, lo, hi)
		}
		draw++
		return hi
	})
	if draw != len(bounds) || reason != 0 || effect.Mask != 0x57 || effect.Values != [7]int32{11, 22, 33, 0, 25, 0, 2} {
		t.Fatal(draw, effect, reason)
	}
}

func TestRecoveryTargets(t *testing.T) {
	l := Login{State: State{HP: 90, ForcePoint: 5, Injury: 25}, Status: Status{Values: [7]int32{100, 20}}}
	item := Item{Text: [13]string{3: "LP20FP10IJ1"}}
	roll := func(lo, hi int) int { return lo }
	effect, reason := item.RecoveryValues(nil, "a", roll)
	if item.RecoveryMode() != 1 || reason != 0 || effect.Mask != 19 {
		t.Fatal(effect, reason)
	}
	actual, reason := l.ApplyRecovery(nil, effect)
	if reason != 0 || actual != [7]int32{10, 9, 0, 0, 1} || l.State.HP != 100 || l.State.Injury != 0 {
		t.Fatal(actual, reason)
	}
	pet := &Pet{Fields: [73]int32{0: 3}, Text: [5]string{2: "a"}}
	item.Text[3] = "LO10"
	if effect, reason = item.RecoveryValues(pet, "b", roll); reason != 0 || effect.Mask != 0 {
		t.Fatal("foreign pet")
	}
	if effect, reason = item.RecoveryValues(pet, "a", roll); reason != 0 || effect.Values[3] != 900 {
		t.Fatal("owner")
	}
	item.Text[3] = "SS1"
	if _, reason = item.RecoveryValues(pet, "a", roll); reason != 1355 {
		t.Fatal("pet skill slots")
	}
}
