package game

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleEnemySummon(t *testing.T) {
	d := worldData()
	d.Skills = &resource.Skills{TechIndex: map[int32]int{9300: 0}, Techs: []resource.Tech{{Fields: [12]int32{9300, 2: 93, 8: 10}, Text: [3]string{2: "AR:2"}}}}
	d.Enemies = &resource.Enemies{
		Last:    map[int32]int{30: 1},
		AI:      map[int32]resource.AI{7: {{Condition: 0, Target: 0, Action: 9300, Parameter: 99}}},
		Enemies: []resource.Enemy{{Fields: [46]int32{43: 30, 44: 40}}, {Fields: [46]int32{0: 30, 2: 5, 3: 5, 7: -1, 11: 77, 21: 100, 31: 77, 36: 1000}}},
		Bases:   []resource.EnemyBase{{Name: "影", Fields: [45]int32{1: 100, 2: 2, 3: 7, 14: 100, 29: 10000, 30: -1}}},
	}
	d.Items = &resource.Items{Index: map[int32]int{77: 0}, Templates: make([]resource.Template, 1)}
	d.Items.Templates[0].Fields[0] = 77
	w, err := NewWorld(d, Capacity{Connections: 1, Pets: 1, NPCs: 1, Items: 3, Objects: 2, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	g := character.PetFactory{Data: d, Config: config.Primary{"petdropbpmax": "0"}, Identity: character.NewGenerator(3)}
	var draws [][2]int
	roll := func(lo, hi int) int {
		draws = append(draws, [2]int{lo, hi})
		if lo == 90 {
			return 100
		}
		if hi == 999999 {
			return 1
		}
		return lo
	}
	h, _ := w.AcquireBattle(100, roll)
	b, _ := w.Battle(h)
	b.Type, b.Initiator, b.SideKind[1], b.SkillFlags = 1, 0, 1, 4
	now := time.Unix(200, 0)
	l := &character.Login{State: character.State{WhichType: 1, HP: 100}, Status: character.Status{Values: [7]int32{100, 4: 100}}}
	b.Insert(0, 0, BattleActor{Number: 0, Player: l})
	b.Insert(1, 5, BattleActor{Number: 100, AI: 7, Spawn: &BattleSpawn{BattleEnemy: &character.BattleEnemy{Index: 0}, Talk: -1}, Enemy: BattleView{Kind: 2, HP: 100, FP: 50, MaxHP: 100, MaxFP: 50}})
	if !b.Initialize(BattleNotices{Summon: func(pos int, at time.Time) bool { return w.Summon(h, g, pos, at) }}) || !b.swapRows(15, true) {
		t.Fatal("init")
	}
	a := &b.Entry(100).Actor
	b.Entry(0).Actor.State = 3
	b.Entry(0).Actor.Commands[0] = resource.Command{Action: 1, Tech: -1, Target: -1}
	if !b.EnemyCommands(0, d) || a.Commands[0].Action != 81 || a.Commands[0].Target != 10 || a.PreviousRule != 0 {
		t.Fatal(a.Commands, draws)
	}
	const head = "SKL|s2454|fA|i49|l1E|pFFFFFFFF|0|aA|"
	d.Enemies.Bases[0].Name = strings.Repeat("x", 256)
	draws = nil
	if w.Summon(h, g, 10, now) || b.AtPosition(15) != nil || len(w.npcs.free) != 1 || len(w.items.free) != 2 || len(draws) != 17 || draws[0] != [2]int{0, 1} {
		t.Fatal("rollback", draws, w.npcs.free, w.items.free)
	}
	d.Enemies.Bases[0].Name = "影"
	b.Output = nil
	draws = nil
	if err := b.ExecuteTurn(200, d, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	summoned := b.AtPosition(15)
	if summoned == nil || summoned != &b.Roster[1][0] || summoned.Actor.State != 4 || summoned.Actor.ActionFlags&0x400 == 0 || summoned.Actor.Spawn.Experience != 0 || len(w.items.free) != 2 || a.Enemy.FP != 50 || !strings.Contains(string(b.Transcript), head+"F|影|a2710|5|") || !strings.Contains(string(b.Transcript), "|1000001|FF|") {
		t.Fatal("summon", string(b.Transcript), draws)
	}
	draws = nil
	b.Output = nil
	if !w.Summon(h, g, 10, now) || string(b.Output) != head+"FF|" || len(draws) != 1 {
		t.Fatal("full pool", draws, string(b.Output))
	}
	if !w.ReleaseBattle(h) || len(w.npcs.free) != 1 || len(w.items.free) != 2 {
		t.Fatal("leak")
	}
}
