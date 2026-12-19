package character

import (
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/resource"
)

type BattleEnemy struct {
	ID                            Identity
	Index                         int
	Initial                       resource.EnemyAttributes
	Values                        [7]int32
	Level, Experience, Accounting int32
}

func (g PetFactory) CapturePet(source *BattleEnemy, hp, fp int32) *Pet {
	if source == nil || g.Data == nil || g.Data.Enemies == nil || g.Roll == nil {
		return nil
	}
	defs := g.Data.Enemies
	if uint(source.Index) >= uint(len(defs.Enemies)) {
		return nil
	}
	def := defs.Enemies[source.Index]
	if uint(def.Base) >= uint(len(defs.Bases)) {
		return nil
	}
	exp, ok := g.Data.Progression.Experience(false, int(source.Level), int(g.Config.Integer("maxlevel", 130)))
	if !ok {
		return nil
	}
	rules, err := ReadStatRules(g.Config)
	if err != nil {
		return nil
	}
	p := g.buildPet(def, defs.Bases[def.Base], source.Level, rules, source.ID, source.Initial, exp)
	p.Fields[9], p.Fields[10], p.Fields[53] = hp, fp, source.Level
	return p
}

func (g PetFactory) NewBattleEnemy(index int, level, spread int32, now time.Time) *BattleEnemy {
	if g.Data == nil || g.Data.Enemies == nil || g.Roll == nil || g.Identity == nil {
		return nil
	}
	defs := g.Data.Enemies
	if index < 0 || index >= len(defs.Enemies) {
		return nil
	}
	enemy := &defs.Enemies[index]
	if enemy.Base < 0 || enemy.Base >= len(defs.Bases) {
		return nil
	}
	base := &defs.Bases[enemy.Base]
	rules, err := ReadStatRules(g.Config)
	if err != nil {
		return nil
	}
	if level > 0 && enemy.Fields[41] != 0 {
		level += spread + 1
	} else {
		lo, hi := enemy.Fields[2], enemy.Fields[3]
		if level > 0 {
			lo, hi = max(1, level-spread), level+spread
		}
		if lo > hi {
			lo, hi = hi, lo
		}
		level = lo
		if lo != hi {
			level = int32(g.Roll(int(lo), int(hi)))
		}
	}
	id, initial, ok := g.drawAttributes(*base, level, now)
	if !ok {
		return nil
	}
	out := &BattleEnemy{ID: id, Index: index, Initial: initial, Level: level, Accounting: enemy.Fields[8]}
	if out.Accounting <= 0 {
		out.Experience = enemy.Fields[7]
		if out.Experience == -1 {
			out.Experience, ok = enemyExperience(level-1, base.Fields[30], g.Roll)
			if !ok {
				return nil
			}
		}
	}
	attrs := initial.Attributes
	for i, n := range attrs {
		attrs[i] = n * 10 / 10
	}
	out.Values = rules.Enemy.base(attrs)
	out.Values[6] = max(0, out.Values[6])
	if strings.Contains(enemy.Names[0], "|") {
		out.Values[0] *= 2
	}
	return out
}

func (g PetFactory) NewBattleGuardian(index int, level int32, now time.Time, bonus resource.Random) *BattleEnemy {
	if g.Data == nil || g.Data.Enemies == nil || g.Roll == nil || g.Identity == nil || bonus == nil {
		return nil
	}
	defs := g.Data.Enemies
	if index < 0 || index >= len(defs.Enemies) {
		return nil
	}
	base := defs.Enemies[index].Base
	if base < 0 || base >= len(defs.Bases) {
		return nil
	}
	rules, err := ReadStatRules(g.Config)
	if err != nil {
		return nil
	}
	id, initial, ok := g.drawBattleAttributes(defs.Bases[base], level, now, bonus, true)
	if !ok {
		return nil
	}
	out := &BattleEnemy{ID: id, Index: index, Initial: initial, Level: level}
	attrs := initial.Attributes
	for i, n := range attrs {
		attrs[i] = n * 10 / 10
	}
	out.Values = rules.Enemy.base(attrs)
	out.Values[6] = max(0, out.Values[6])
	return out
}

func enemyExperience(steps, rate int32, roll resource.Random) (int32, bool) {
	if steps < 0 {
		return 0, true
	}
	table := [100]int32{
		7, 13, 20, 27, 33, 40, 47, 53, 60, 67,
		80, 93, 113, 133, 153, 173, 193, 213, 240, 267,
		293, 320, 353, 387, 420, 453, 487, 520, 560, 600,
		640, 680, 727, 773, 820, 867, 913, 960, 1013, 1067,
		1120, 1173, 1233, 1293, 1353, 1413, 1473, 1533, 1600, 1667,
		1733, 1800, 1873, 1947, 2020, 2093, 2167, 2240, 2320, 2400,
		2480, 2560, 2647, 2733, 2820, 2907, 2993, 3080, 3173, 3267,
		3360, 3453, 3553, 3653, 3753, 3853, 3953, 4053, 4160, 4267,
		4373, 4480, 4593, 4707, 4820, 4933, 5047, 5160, 5280, 5400,
		5520, 5640, 5767, 5893, 6020, 6147, 6273, 6400, 6533, 6667,
	}
	if rate < 0 {
		rate = 100
	}
	n := roll(90, 110)
	if n < 90 || n > 110 {
		return 0, false
	}
	value := float32(n) / 100 * float32(table[min(99, steps)])
	return max(1, trunc(float64(value*(float32(rate)/100)))), true
}
