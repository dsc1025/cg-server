package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
	"testing"
)

func TestBattleTurnIsolation(t *testing.T) {
	d := worldData()
	d.Skills = &resource.Skills{}
	d.Enemies = &resource.Enemies{AI: map[int32]resource.AI{7: {
		{Condition: 36, Target: 2, Action: 7400, Parameter: 99},
		{Condition: 0, Target: 0, Action: 15000, Parameter: 99},
	}}}
	w, err := NewWorld(d, Capacity{Connections: 2, Pets: 1, Items: 3, Objects: 2, Battles: 2})
	if err != nil {
		t.Fatal(err)
	}
	var battles [2]*BattleRuntime
	var handles [2]Handle[BattleRuntime]
	var draws [2][][2]int
	var messages [2][]string
	for i := range battles {
		h, ok := w.AcquireBattle(100, func(lo, hi int) int {
			draws[i] = append(draws[i], [2]int{lo, hi})
			return lo
		})
		if !ok {
			t.Fatal("capacity")
		}
		handles[i] = h
		b, _ := w.Battle(h)
		battles[i] = b
		b.Type, b.Initiator, b.SideKind[1], b.SkillFlags = 1, i, 1, 4
		l := &character.Login{State: character.State{WhichType: 1, HP: 100}, Status: character.Status{Values: [7]int32{100, 4: 100}}, Items: []*character.Item{nil, nil, {Enabled: true, Fields: [79]int32{3: 4}}}}
		b.Insert(0, 0, BattleActor{Number: i, Player: l})
		b.Insert(1, 0, BattleActor{Number: 2 + i, AI: 7, Enemy: BattleView{Kind: 2, HP: 10, MaxHP: 10}})
		if !b.Initialize(BattleNotices{Deliver: func(n int, s string) {
			if n != i || !b.Executing() || w.ReleaseBattle(h) || b.ExecuteTurn(999, d, ReadBattleRules(nil)) == nil {
				t.Fatal("reentrant callback", n, i)
			}
			messages[i] = append(messages[i], s)
		}}) {
			t.Fatal("initialize")
		}
	}
	for round, want := range []string{"M|bg|0|bg|a|", "M|bg|0|POS|A|", "M|bg|0|bg|f|"} {
		for _, i := range []int{round % 2, 1 - round%2} {
			b := battles[i]
			b.Round = int32(round + 1)
			a := &b.Entry(i).Actor
			a.State = 3
			a.Commands[0] = resource.Command{Action: 1, Target: -1, Tech: -1}
			weapon := a.Player.Items[2]
			weapon.Enabled = round != 1
			before := *weapon
			if !b.EnemyCommands(0, d) {
				t.Fatal("AI")
			}
			cmd := b.Entry(i + 2).Actor.Commands[0]
			if round == 1 && (cmd.Action != 2 || cmd.Target != 10) || round != 1 && (cmd.Action != 1 || cmd.Target != 0) {
				t.Fatal("decision", cmd)
			}
			now := int32(120 + round)
			if err := b.ExecuteTurn(now, d, ReadBattleRules(nil)); err != nil {
				t.Fatal(err)
			}
			if b.Now != now || len(messages[i]) != round+1 || messages[i][round] != want || *weapon != before || b.Executing() {
				t.Fatal(i, round, messages, b.Now)
			}
		}
		if !slices.Equal(draws[0], draws[1]) {
			t.Fatal("draws", draws)
		}
	}
	if !slices.Equal(draws[0], [][2]int{{0, 99}, {10, 20}, {0, 99}, {0, 99}, {0, 99}, {0, 99}, {10, 20}, {0, 99}}) {
		t.Fatal(draws)
	}
	if !w.ReleaseBattle(handles[0]) || string(battles[1].Transcript) != "M|bg|0|bg|f|" || !w.ReleaseBattle(handles[1]) {
		t.Fatal("release")
	}
}
