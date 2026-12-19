package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleErosion(t *testing.T) {
	for _, tc := range []struct {
		option string
		state  int32
		result string
		wear   bool
	}{
		{"SR:100", 0, "80001|FF|CHT|14|4|3|0|gear A", true},
		{"SR:99", 0, "1|FF|", false},
		{"SR:100", 1, "10000001|FF|", false},
	} {
		q, l := skillAttackFixture(t, 2600, tc.option)
		q.notices.Messages = resource.Messages{759: "gear %s"}
		a := &q.Entry(1).Actor
		a.Commands[0].Target = 0
		a.TypeState = tc.state
		l.State.Name = "A"
		l.Items = make([]*character.Item, 9)
		for i := range l.Items {
			l.Items[i] = &character.Item{Fields: [79]int32{63: 1, 65: int32(i * 5)}}
		}
		l.Items[4].Fields[63] = 0
		if !q.erosion(0) || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|a0|d0|f"+tc.result || l.State.ForcePoint != 43 || q.HitCounts[0] != 1 {
			t.Fatal(tc, string(q.Output), l.State.ForcePoint)
		}
		for i, item := range l.Items {
			want, previous := int32(i*5), int32(0)
			if tc.wear && i > 0 && i < 8 && i != 4 {
				want, previous = max(1, want-10), want
			}
			if item.Fields[65] != want || item.Fields[71] != previous {
				t.Fatal(tc, i, item.Fields)
			}
		}
	}
}
