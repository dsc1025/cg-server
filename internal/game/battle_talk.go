package game

import (
	"fmt"

	"github.com/dsc1025/cg-server/internal/resource"
)

func (b *BattleRuntime) enemyLines(a *BattleActor, event int, d *resource.Data, messages resource.Messages) ([]resource.EnemyLine, bool) {
	if b.Type == 2 || a.Enemy.Kind != 2 || a.Spawn == nil || a.Spawn.Talk < 0 || d == nil || d.Enemies == nil || len(d.Enemies.Talks) == 0 {
		return nil, true
	}
	if event < 1 || event > 26 {
		return nil, false
	}
	if event >= 5 && event <= 25 && (a.PreviousRule == -1 || event < 25 && a.PreviousRule != (event-5)/2) {
		return nil, true
	}
	snapshot, ok := b.Snapshot(int(b.Markers[1]), d.Enemies)
	if !ok {
		return nil, false
	}
	v := a.Enemy
	self := resource.AISelf{HP: v.HP, MaxHP: v.MaxHP, FP: v.FP, MaxFP: v.MaxFP}
	lines := d.Enemies.Lines(a.Spawn.Talk, int32(event), func(k int32, _ int) int32 {
		if k < 0 || k > 93 {
			return -1
		}
		if k >= 90 && k <= 92 {
			if float64(v.FP) >= float64(v.MaxFP)*[3]float64{.25, .15, .05}[k-90] {
				return 1
			}
			return -1
		}
		if k == 93 {
			k = 94
		}
		result := snapshot.Condition(int(k), self, b.roll)
		if result < 0 {
			ok = false
		}
		if result > 0 {
			return 1
		}
		return -1
	}, messages)
	return lines, ok
}

func (b *BattleRuntime) EncounterTalk(d *resource.Data, messages resource.Messages, emit func(string, string, int32, int32)) bool {
	for i := 0; i < 10; i++ {
		a := &b.Roster[1][i].Actor
		if a.Number < 0 || a.Flags&1 != 0 || a.Enemy.HP <= 0 {
			continue
		}
		lines, ok := b.enemyLines(a, 26, d, messages)
		if !ok {
			return false
		}
		for _, line := range lines {
			mode := line.Style16
			if mode >= 3 && mode <= 5 {
				mode -= 3
			}
			emit(a.Enemy.Name, line.Text, line.Style21, mode)
		}
	}
	return true
}

func (b *BattleRuntime) enemyTalk(e *BattleEntry, event int, d *resource.Data) bool {
	lines, ok := b.enemyLines(&e.Actor, event, d, b.notices.Messages)
	if !ok {
		return false
	}
	out := &b.Output
	duration := 0x30
	if event == 25 {
		duration = 0
		out = &b.Deferred
	}
	for _, line := range lines {
		text := fmt.Sprintf("CHT|%X|%X|%X|%X|%s: %s|", e.Fields[1]*10+e.Fields[0], line.Style21, line.Style16, duration, e.Actor.Enemy.Name, line.Text)
		if len(text) >= 1024 || !out.Append(text) {
			return false
		}
	}
	if len(lines) > 0 && (event == 3 || event >= 5 && event < 25) {
		return b.flush()
	}
	return true
}

func (b *BattleRuntime) sideTalk(event int, d *resource.Data) bool {
	for i := 0; i < 10; i++ {
		e := &b.Roster[1][i]
		if e.Actor.Number >= 0 && !b.enemyTalk(e, event, d) {
			return false
		}
	}
	return true
}

func (b *BattleRuntime) actionTalk(e *BattleEntry, event int, d *resource.Data) bool {
	if e.Actor.Enemy.Kind != 2 {
		return true
	}
	if !b.enemyTalk(e, event, d) {
		return false
	}
	rule := e.Actor.PreviousRule
	return uint(rule) >= 10 || b.enemyTalk(e, rule*2+event+2, d)
}
