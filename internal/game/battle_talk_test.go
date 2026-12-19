package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleEnemyTalk(t *testing.T) {
	draws := 0
	b, d, _ := orderFixture(t, func(lo, hi int) int { draws++; return lo })
	e := b.Entry(2)
	e.Actor.Spawn = &BattleSpawn{Talk: 42}
	e.Actor.Enemy.Name = "影"
	e.Actor.Enemy.FP, e.Actor.Enemy.MaxFP = 15, 100
	e.Actor.PreviousRule = 1
	row := [26]int32{42, 1, 3, 7, 4, 8, 0, 91, 0, 1, 0, 1, 2, 3, 4, 5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}
	d.Enemies = &resource.Enemies{TalkIndex: map[int32]int{42: 0}, Talks: [][26]int32{row}}
	b.notices.Messages = resource.Messages{1: "开", 2: "前", 3: "选", 4: "后", 5: "末"}
	if err := b.ExecuteTurn(100, d, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	want := "M|CHT|A|6|1|30|影: 开|bg|0|CHT|A|7|2|30|影: 前|CHT|A|8|3|30|影: 选|bg|a|CHT|A|9|4|30|影: 后|CHT|A|A|5|30|影: 末|"
	if string(b.Transcript) != want {
		t.Fatal(string(b.Transcript))
	}
	d.Enemies.Talks[0] = [26]int32{42, 26, 26, 25, 2, 5, 90, 91, 92, 0, 1, 1, 2, 3, 4, 5, 3, 5, 7, 8, 9, 1, 2, 3, 4, 5}
	before := draws
	calls := 0
	if !b.EncounterTalk(d, b.notices.Messages, func(name, text string, color, mode int32) {
		calls++
		if name != "影" || text != "前" || color != 2 || mode != 2 {
			t.Fatal(name, text, color, mode)
		}
	}) || calls != 1 {
		t.Fatal(calls)
	}
	if !b.enemyTalk(e, 5, d) || !b.enemyTalk(e, 25, d) || !b.sideTalk(2, d) || draws != before || string(b.Deferred) != "CHT|A|3|7|0|影: 选|" || string(b.Output) != "CHT|A|4|8|30|影: 后|" {
		t.Fatal(draws, before, string(b.Deferred), string(b.Output))
	}
	b.roll = func(lo, hi int) int { return hi + 1 }
	if b.enemyTalk(e, 4, d) == false {
		t.Fatal("no match")
	}
	e.Actor.PreviousRule = 0
	if b.enemyTalk(e, 5, d) {
		t.Fatal("invalid random draw")
	}
}
