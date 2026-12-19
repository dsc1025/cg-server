package game

import (
	"slices"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func targetFixture(t *testing.T, slots ...int) (battleTargets, *[][2]int) {
	t.Helper()
	var draws [][2]int
	b, d, _ := orderFixture(t, func(lo, hi int) int { draws = append(draws, [2]int{lo, hi}); return lo })
	for _, i := range slots {
		if slot, code := b.Insert(1, i, BattleActor{Number: 10 + i, Enemy: BattleView{Kind: 2, HP: 100, MaxHP: 100}}); code != 0 || slot != i {
			t.Fatal(i, slot, code)
		}
	}
	draws = nil
	return b.targets(d), &draws
}

func TestBattleRetarget(t *testing.T) {
	q, draws := targetFixture(t, 1, 2, 5, 6)
	pet := &character.Pet{}
	pet.Fields[0], pet.Fields[9] = 3, 50
	if _, code := q.Insert(0, 0, BattleActor{Number: 3, Pet: pet, Owner: 1}); code != 0 {
		t.Fatal(code)
	}
	if q.Reachable(0, 10, nil) || q.Reachable(0, 11, nil) || !q.Reachable(0, 12, nil) || !q.Reachable(0, 15, nil) {
		t.Fatal("paired shielding")
	}
	q.AtPosition(12).Actor.State = 5
	q.AtPosition(16).Actor.State = 5
	q.AtPosition(10).Actor.Flags = 1
	for _, replace := range []bool{true, false} {
		*draws = nil
		hits, ok := q.selectTargets(0, 10, replace)
		if !ok || replace && !slices.Equal(hits, []int{15}) || !replace && len(hits) != 0 || !slices.Equal(*draws, [][2]int{{1, 10}}) {
			t.Fatal(replace, hits, *draws)
		}
	}
	q.AtPosition(15).Actor.Flags = 1
	if got, ok := q.retarget(0, 10); !ok || got != -1 {
		t.Fatal(got)
	}
	q.AtPosition(0).Actor.Player.Items = []*character.Item{nil, nil, {Enabled: true, Fields: [79]int32{3: 4}}}
	if got, ok := q.retarget(0, 10); !ok || got != 11 {
		t.Fatal("ranged", got)
	}
	q.AtPosition(11).reset()
	if got, ok := q.retarget(0, 11); !ok || got != -1 {
		t.Fatal("gone", got)
	}
	q.AtPosition(12).Actor.State = 3
	q.AtPosition(16).Actor.State = 3
	*draws = nil
	if got, ok := q.retarget(0, 11); !ok || got != 12 || !slices.Equal(*draws, [][2]int{{1, 10}, {0, 1}}) {
		t.Fatal(got, *draws)
	}
	q.roll = func(lo, hi int) int { return hi + 1 }
	if _, ok := q.selectTargets(0, 11, false); ok {
		t.Fatal("invalid draw")
	}
}

func TestBattleTargetGroups(t *testing.T) {
	q, _ := targetFixture(t, 1, 2, 3, 4, 5, 6, 7, 8, 9)
	q.AtPosition(11).Actor.Enemy.HP = 0
	q.AtPosition(12).Actor.Flags = 1
	q.AtPosition(13).Actor.State = 5
	q.AtPosition(14).Actor.State = 0
	for _, tc := range []struct {
		target int
		want   []int
	}{
		{30, []int{10, 15}}, {39, []int{19, 17}}, {40, []int{0}}, {41, []int{10, 15, 16, 17, 18, 19}}, {42, []int{0, 10, 15, 16, 17, 18, 19}}, {50, []int{50}}, {-1, nil},
	} {
		got, ok := q.selectTargets(0, tc.target, true)
		if !ok || !slices.Equal(got, tc.want) {
			t.Fatal(tc.target, got)
		}
	}
	var buf [41]int
	n, ok := q.reviveTargets(0, 30, &buf)
	if !ok || n != 4 || !slices.Equal(buf[:5], []int{10, 15, 11, 12, -1}) {
		t.Fatal(buf)
	}
	for i := range buf {
		buf[i] = -1
	}
	if n, ok = q.reviveTargets(0, 42, &buf); !ok || n != 1 || buf[0] != 0 || buf[11] != 10 || buf[13] != 11 || buf[15] != 12 {
		t.Fatal(n, buf)
	}
	for i := 10; i < 20; i++ {
		q.AtPosition(i).reset()
	}
	if got, ok := q.selectTargets(0, 30, false); !ok || !slices.Equal(got, []int{0, 0, 0, 0}) {
		t.Fatal(got)
	}
	if n, ok = q.reviveTargets(0, 30, &buf); !ok || n != 4 || !slices.Equal(buf[:5], []int{0, 0, 0, 0, -1}) {
		t.Fatal(buf)
	}
}

func TestBattleTargetSkillFlags(t *testing.T) {
	q, draws := targetFixture(t, 1)
	a := &q.AtPosition(0).Actor
	a.Commands[0].Tech = 100
	if hit, ok := q.retarget(0, 0); !ok || hit != -1 || len(*draws) != 0 {
		t.Fatal(hit, *draws)
	}
	q.data.Skills.Techs[0].Fields[5] = 8
	if hit, ok := q.retarget(0, 3); !ok || hit != 0 || len(*draws) != 0 {
		t.Fatal(hit, *draws)
	}
	q.data.Skills.Techs[0].Fields[5] = 32
	if hit, ok := q.retarget(0, 0); !ok || hit != 10 || len(*draws) != 2 {
		t.Fatal(hit, *draws)
	}
	a.Commands[0].Tech = -1
	q.AtPosition(11).reset()
	if hit, ok := q.retarget(0, 1); !ok || hit != -1 {
		t.Fatal(hit)
	}
}

func TestBattleRedirect(t *testing.T) {
	q, _ := targetFixture(t, 1)
	e := q.AtPosition(0)
	cmd := &e.Actor.Commands[0]
	e.Fields[49], e.Fields[50], e.Fields[51] = 11, 2, 10000
	cmd.Target = 30
	if !q.swapRows(11, true) {
		t.Fatal("swap")
	}
	if err := q.ExecuteTurn(200, q.data, ReadBattleRules(nil)); err != nil || cmd.Target != 36 || e.Fields[53] != 1 || e.Fields[50] != 1 {
		t.Fatal(err, cmd, e.Fields)
	}
	q.AtPosition(16).reset()
	if !q.prepareTarget(0, 0, e, &e.Actor) || e.Fields[49] != 0 || e.Fields[51] != 0 || e.Fields[53] != 0 {
		t.Fatal("missing destination", e.Fields)
	}
	e.Fields[69] = 1
	q.selection = func() uint32 { return 0xf0000001 }
	q.roll = func(lo, hi int) int {
		if hi == 19 {
			return 10
		}
		return lo
	}
	if !q.prepareTarget(0, 0, e, &e.Actor) || cmd.Target != 10 || cmd.Action != 4 || e.Actor.ActionFlags&0x8000 == 0 {
		t.Fatal(cmd)
	}
}

func TestBattleForcedTargetTransfer(t *testing.T) {
	q, _ := targetFixture(t, 1)
	source := q.AtPosition(10)
	source.Fields[58] = 1
	sequence := [][3]int{{10, 19, 10}, {10, 19, 11}, {1, 10, 7}, {0, 99, 49}}
	q.roll = func(lo, hi int) int {
		if len(sequence) == 0 || lo != sequence[0][0] || hi != sequence[0][1] {
			t.Fatalf("draw %d..%d remaining %v", lo, hi, sequence)
		}
		n := sequence[0][2]
		sequence = sequence[1:]
		return n
	}
	if !q.prepareTarget(10, 1, source, &source.Actor) || len(sequence) != 0 || source.Fields[58] != 0 || q.AtPosition(11).Fields[58] != 1 {
		t.Fatal("transfer", sequence, source.Fields, q.AtPosition(11).Fields)
	}
	if cmd := source.Actor.Commands[0]; cmd.Action != 4 || cmd.Target != 11 || cmd.Tech != 0 {
		t.Fatal(cmd)
	}
}
