package game

import "testing"

func TestMagicSpiritThresholds(t *testing.T) {
	for _, tc := range []struct {
		spirit        int32
		player, other float32
	}{
		{69, .1, .4}, {70, .3, .6}, {80, .4, .7}, {90, .6, .9}, {98, .7, .95},
		// Native float32 division followed by multiplication truncates 106/100*100 to 105.
		{106, .7, .95}, {107, .9, 1.05}, {114, 1, 1.1}, {120, 1.1, 1.1},
	} {
		if p, o := magicSpiritRate(true, tc.spirit, 100), magicSpiritRate(false, tc.spirit, 100); p != tc.player || o != tc.other {
			t.Fatal(tc, p, o)
		}
	}
	m := ReadBattleRules(nil).Magic
	for _, tc := range []struct {
		kind   int32
		riding bool
		want   int32
	}{{1, false, 840}, {3, false, 760}, {3, true, 950}, {2, false, 760}} {
		if n := m.amount(tc.kind, 123, 123, 100, 1, 100, tc.riding, 100, 1000); n != tc.want {
			t.Fatal(tc, n)
		}
	}
}

func TestMagicElementRounding(t *testing.T) {
	a, d := [4]float32{100}, [4]float32{0, 100}
	if n := magicElementRate(d, a, 35, 0, true); n != -34 {
		t.Fatal(n)
	}
	if n := magicElementRate(d, a, 35, 0, false); n != -35 {
		t.Fatal(n)
	}
	q, _ := skillAttackFixture(t, 46, "M2:30 M3:70")
	actor := &q.AtPosition(0).Actor
	source, ok := q.spellElements(actor, damageActor{}, 20)
	if !ok || source != [4]float32{0, 30, 70, 0} {
		t.Fatal(source, ok)
	}
	source, ok = q.spellElements(actor, damageActor{elements: [4]int32{10, 20, 30, 40}, reverse: 1}, 31)
	if !ok || source != [4]float32{30, 40, 10, 20} {
		t.Fatal(source, ok)
	}
}
