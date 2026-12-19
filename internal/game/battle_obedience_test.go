package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func obedienceFixture(t *testing.T, loyalty int32) (battleTargets, *BattleActor) {
	t.Helper()
	q, _ := targetFixture(t)
	l := q.Entry(1).Actor.Player
	p := &character.Pet{Fields: [73]int32{0: 3, 9: 20, 70: 2}, Loyalty: loyalty}
	p.Status.Values[0] = 20
	l.Pets = map[int]*character.Pet{0: p}
	l.State.DefaultPet = 0
	if _, code := q.Insert(0, 0, BattleActor{Number: 3, Owner: 1, Pet: p}); code != 0 {
		t.Fatal(code)
	}
	a := &q.Entry(3).Actor
	a.State = 3
	a.Commands[0] = resource.Command{Action: 11, Tech: -1, Target: 10}
	return q, a
}

func TestBattleObedienceBoundaries(t *testing.T) {
	for _, tc := range []struct {
		loyalty              int32
		draw, choice         int
		action, target, tech int32
	}{
		{0, 82, 0, 11, 10, -1},
		{0, 83, 1, 7, 10, -1},
		{4, 77, 2, 2, 10, -1},
		{5, 73, 3, 0, -1, -1},
		{10, 44, 3, 0, -1, -1},
		{10, 45, 4, 1, 10, 0x1ce8},
		{10, 72, 4, 1, 10, 0x1ce8},
		{10, 73, 5, 4, 0, 0x1c84},
		{20, 49, 5, 4, 10, 0x1c84},
		{75, 5, 6, 11, 10, -1},
		{80, 1, 6, 11, 10, -1},
		{100, 99, 6, 11, 10, -1},
	} {
		q, a := obedienceFixture(t, tc.loyalty)
		calls := 0
		q.selection = func() uint32 { calls++; return uint32((uint64(tc.draw)*2 - 1) << 31 / 99) }
		got, ok := q.obedienceChoice(5, a)
		want := 1
		if tc.choice == 5 {
			want = 2
		}
		if !ok || got != tc.choice || a.Commands[0] != (resource.Command{Action: tc.action, Target: tc.target, Tech: tc.tech}) || calls != want {
			t.Fatal(tc, got, a.Commands[0], calls)
		}
	}
}
func TestBattleObedienceBreaksCombo(t *testing.T) {
	q, a := obedienceFixture(t, 0)
	q.selection = func() uint32 { return 0xffffffff }
	cmd := &q.Entry(1).Actor.Commands[0]
	cmd.Action = 11
	q.Order = []BattleAction{{Number: 1, Combination: 2}, {Number: 3, Combination: 2}}
	if !q.combinationReady(0, 0) || cmd.Action != 4 || q.Order[1].Combination != -1 || a.Commands[0].Action != 7 || len(q.Output) != 0 {
		t.Fatal(q.Order, *cmd, a.Commands[0])
	}
	if obeyed, left, ok := q.obedience(5, false); obeyed || left || !ok || !q.changePet(5) || q.Entry(3) != nil || string(q.Output) != "PNO|a5|MON|m0|0|pFFFFFFFF|" {
		t.Fatal(string(q.Output))
	}
}
func TestBattleRecallTurn(t *testing.T) {
	q, a := obedienceFixture(t, 0)
	q.selection = func() uint32 { return 0xffffffff }
	a.Commands[0] = resource.Command{Action: 1, Tech: -1, Target: -1}
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil || q.Entry(3) != nil || !strings.Contains(string(q.Transcript), "PNO|a5|MON|m0|0|pFFFFFFFF|") || strings.Contains(string(q.Transcript), "ACT|5|") {
		t.Fatal(err, string(q.Transcript))
	}
}

func TestBattlePassivePromotion(t *testing.T) {
	for _, fp := range []int32{6, 7, 14} {
		q, l := skillGainFixture(t)
		q.data.Skills.Skills[0].Fields[2] = 2
		l.State.ForcePoint = fp
		a := &q.Entry(1).Actor
		a.Commands[0] = resource.Command{Action: 37, Tech: 100, Target: 10}
		a.Commands[1] = a.Commands[0]
		recalculated := 0
		q.notices.Recalculate = func(actor *BattleActor) bool { recalculated++; return actor == a }
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if recalculated != 1 {
			t.Fatal(recalculated)
		}
		expected := map[int32]string{6: "M|ACT|0|", 7: "M|CFP|a0|d7|ACT|0|", 14: "M|CFP|a0|d7|ACT|0|CFP|a0|d7|"}
		if string(q.Transcript) != expected[fp] || l.State.ForcePoint != fp%7 || l.Skills[0].Experience != fp/7*10 || fp < 14 && (a.Commands[0].Action != 0 || a.Commands[0].Tech != -1 || a.Commands[0].Target != -1) {
			t.Fatal(fp, string(q.Transcript), l.State.ForcePoint, l.Skills, a.Commands)
		}
	}
}
func TestBattleQueuedActor(t *testing.T) {
	q, l := skillGainFixture(t)
	a := &q.Entry(1).Actor
	before := a.Commands
	if !q.swapRows(0, true) {
		t.Fatal("move")
	}
	q.queued = []queuedBattleAction{{2, resource.Command{Action: 1, Tech: -1}}, {1, resource.Command{Action: 29, Target: 10, Tech: 100}}}
	if err := q.dispatchQueued(ReadBattleRules(nil), time.Unix(123, 0)); err != nil || a.Commands != before || len(q.queued) != 0 || l.State.ForcePoint != 43 || string(q.Output) != "bg|a|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a5|dA|0|FF|" {
		t.Fatal(err, string(q.Output), a.Commands, before)
	}
	q.queued = []queuedBattleAction{{1, resource.Command{Action: 99999}}}
	if q.dispatchQueued(ReadBattleRules(nil), time.Time{}) == nil || a.Commands != before || len(q.queued) != 0 {
		t.Fatal("failed restoration")
	}
}
