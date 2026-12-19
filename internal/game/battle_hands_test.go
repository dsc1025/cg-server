package game

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleHandOutput(t *testing.T) {
	for _, emit := range []bool{false, true} {
		q, _ := targetFixture(t)
		q.Entry(2).Actor.Commands[0].Action = 0
		a := &q.Entry(1).Actor
		a.Commands[0] = resource.Command{Action: 3, Tech: -1, Target: 255}
		q.notices.Hands = func(owner, selection int) (bool, bool, bool) {
			if owner != 1 || selection != 255 {
				t.Fatal(owner, selection)
			}
			if emit {
				a.Player.State.BaseImageNumber = 0xabcd
				a.Player.Status.Values[2] = 45
			}
			return emit, emit, true
		}
		notified := false
		q.notices.HandsMessage = func(string) { notified = true }
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if notified != emit || emit && (string(q.Transcript) != "M|EQU|0|ABCD|ABCD|" || a.Values[2] != 45) || !emit && string(q.Transcript) != "M|" {
			t.Fatal(emit, string(q.Transcript), a.Values)
		}
	}
}
