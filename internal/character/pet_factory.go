package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"time"
)

type PetFactory struct {
	Data          *resource.Data
	Config        config.Primary
	Identity      *Generator
	Roll, Shuffle resource.Random
	WalkInterval  int32
}

func (g PetFactory) NewPet(index int, level, spread int32, now time.Time) *Pet {
	if g.Data == nil || g.Data.Enemies == nil || g.Roll == nil || g.Identity == nil {
		return nil
	}
	defs := g.Data.Enemies
	if index < 0 || index >= len(defs.Enemies) {
		return nil
	}
	enemy := defs.Enemies[index]
	if enemy.Base < 0 || enemy.Base >= len(defs.Bases) {
		return nil
	}
	base := defs.Bases[enemy.Base]
	rules, err := ReadStatRules(g.Config)
	if err != nil {
		return nil
	}
	switch {
	case level < 1:
		level = int32(g.Roll(int(enemy.Fields[2]), int(enemy.Fields[3])))
	case enemy.Fields[41] == 0:
		level = int32(g.Roll(int(max(1, level-spread)), int(level+spread)))
	default:
		level += spread + 1
	}
	id, initial, ok := g.drawAttributes(base, level, now)
	if !ok {
		return nil
	}
	if enemy.Fields[8] <= 0 && enemy.Fields[7] == -1 && level > 0 {
		g.Roll(90, 110)
	}
	exp, ok := g.Data.Progression.Experience(false, int(level), int(g.Config.Integer("maxlevel", 130)))
	if !ok {
		return nil
	}
	return g.buildPet(enemy, base, level, rules, id, initial, exp)
}

func (g PetFactory) drawAttributes(base resource.EnemyBase, level int32, now time.Time) (Identity, resource.EnemyAttributes, bool) {
	return g.drawBattleAttributes(base, level, now, g.Roll, false)
}

func (g PetFactory) drawBattleAttributes(base resource.EnemyBase, level int32, now time.Time, bonusRoll resource.Random, guardian bool) (Identity, resource.EnemyAttributes, bool) {
	growth := g.Roll(5, 10)
	allocation, ok := resource.EnemyAllocation(int(g.Config.Integer("petdropbpmax", 200)), g.Shuffle, g.Roll)
	if !ok {
		return "", resource.EnemyAttributes{}, false
	}
	id, ok := g.Identity.Next(now)
	if !ok {
		return "", resource.EnemyAttributes{}, false
	}
	var bonus [10]int
	for i := range bonus {
		bonus[i] = bonusRoll(0, 4)
	}
	initial, ok := base.InitialAttributes(level-1, growth, allocation, bonus, g.Config.Integer("maxallocpoint", 63), guardian)
	return id, initial, ok
}

func (g PetFactory) buildPet(enemy resource.Enemy, base resource.EnemyBase, level int32, rules StatRules, id Identity, initial resource.EnemyAttributes, exp int32) *Pet {
	pet := &Pet{UUID: string(id), Bonus: initial.Allocation, Capacity: 2000}
	f, b := &pet.Fields, &base.Fields
	f[0], f[1], f[2], f[7], f[8] = 3, b[29], b[29], 5, level
	values := rules.Pet.base(initial.Attributes)
	f[9], f[10] = values[0], values[1]
	if strings.Contains(enemy.Names[0], "|") {
		f[9] *= 2
	}
	copy(f[11:16], initial.Attributes[:])
	f[17] = b[3]
	copy(f[18:28], b[14:24])
	f[28], f[29], f[30], f[31] = b[26], b[27], b[12], b[13]
	f[32], f[33], f[39], f[41] = 5, 10, g.WalkInterval, exp
	f[45], f[50], f[52], f[54] = initial.Packed, b[9], b[28], b[24]
	f[63], f[67], f[69] = int32(g.Roll(0, 4)), initial.Rank, b[0]
	if level > 1 {
		var total int32
		for _, value := range initial.Attributes {
			total += value
		}
		pet.Capacity += total/100 + level*8
	}
	pet.Text[0] = base.Name
	copy(pet.Skills[:], b[35:45])
	var sequence int32
	for i, skill := range pet.Skills {
		if skill != -1 {
			pet.Sequences[i] = sequence
			sequence++
		}
	}
	return pet
}
