package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestLiveWearRules(t *testing.T) {
	q, _ := targetFixture(t)
	r := new(WearRules)
	q.notices.Wear = r
	item := &character.Item{Enabled: true}
	item.Fields[13] = 100
	draw := 0
	q.roll = func(lo, hi int) int { return draw }
	check := func(reason int, after int32) {
		t.Helper()
		item.Fields[65] = 60
		got, ok := q.wearItem(item)
		if !ok || got != reason || item.Fields[65] != after || item.Fields[71] != 60 {
			t.Fatal(draw, got, item.Fields[65])
		}
	}
	check(1, 30)
	if !r.Configure(false, [4]int32{3, -4, 20, 25}) || !r.Configure(true, [4]int32{10000, 20000, 30000, 40000}) {
		t.Fatal("rules")
	}
	check(1, 45)
	draw = 40000
	check(2, 40)
	draw = 70000
	check(0, 56)
	draw = 99999
	check(0, 57)
	if !r.Configure(true, [4]int32{}) {
		t.Fatal("zero")
	}
	draw = 0
	check(0, 60)
}

func TestBattleWearRanges(t *testing.T) {
	q, _ := targetFixture(t)
	for _, tc := range []struct {
		draw, reason int
		after        int32
	}{
		{0, 1, 26}, {1, 2, 41}, {100, 2, 41}, {101, 0, 49}, {10100, 0, 49}, {10101, 0, 50}, {30100, 0, 50}, {30101, 0, 51}, {99999, 0, 51},
	} {
		item := &character.Item{Enabled: true}
		item.Fields[13], item.Fields[65] = 100, 51
		q.roll = func(lo, hi int) int {
			if lo != 0 || hi != 99999 {
				t.Fatal(lo, hi)
			}
			return tc.draw
		}
		reason, ok := q.wearItem(item)
		if !ok || reason != tc.reason || item.Fields[65] != tc.after || item.Fields[71] != 51 {
			t.Fatal(tc, reason, ok, item.Fields)
		}
	}
}

func TestBattleWearRiderOrder(t *testing.T) {
	q, _ := targetFixture(t)
	r := &q.AtPosition(0).Actor
	l := r.Player
	p := &character.Pet{}
	p.Fields[0] = 3
	p.Text[0] = "pet"
	r.Mount = &BattleActor{Number: 3, Owner: r.Number, Pet: p}
	l.State.Name = "owner"
	makeItem := func(name string) *character.Item {
		item := &character.Item{Enabled: true}
		item.Text[0], item.Fields[65] = name, 20
		return item
	}
	l.Items = make([]*character.Item, 9)
	l.Items[0], l.Items[1], l.Items[7], l.Items[8] = makeItem("head"), makeItem("skip"), makeItem("ring"), makeItem("bag")
	l.Items[1].Fields[4] = 16
	p.Equipment[0], p.Equipment[4] = makeItem("armor"), makeItem("charm")
	q.notices.Messages = resource.Messages{660: "%s:", 659: ",", 661: "[%s]", 742: "|"}
	draws := []int{0, 0, 101, 0}
	q.roll = func(lo, hi int) int {
		if len(draws) == 0 {
			t.Fatal("extra draw")
		}
		n := draws[0]
		draws = draws[1:]
		return n
	}
	l.State.Floor = 1401
	if !q.wearHit(0) || len(draws) != 4 {
		t.Fatal("exempt")
	}
	l.State.Floor = 1
	if !q.wearHit(0) || len(draws) != 0 || string(q.Deferred) != "CHT|14|4|3|0|pet:[armor],[charm]|CHT|14|4|3|0|owner:[ring]|" || l.Items[0].Fields[65] != 18 || l.Items[1].Fields[65] != 20 || l.Items[8].Fields[65] != 20 {
		t.Fatal(string(q.Deferred), draws)
	}
}
