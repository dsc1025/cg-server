package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"time"
)

type BattleSpawn struct {
	*character.BattleEnemy
	baseCounter int32
	Slot        Handle[NPC]
	Items       [28]Handle[OwnedItem]
	Talk        int32
}

func (w *World) releaseSpawn(s *BattleSpawn) {
	if s == nil {
		return
	}
	for _, item := range s.Items {
		releaseDrop(item)
	}
	w.npcs.Release(s.Slot)
}

func (b *BattleRuntime) drawDrops(def *resource.Enemy, emit func(int, int32)) bool {
	f := &def.Fields
	for i, rate := range f[21:31] {
		if rate == 0 {
			continue
		}
		draw, ok := b.draw(0, 999999)
		if !ok {
			return false
		}
		if draw < rate*10000 {
			emit(8+i, f[11+i])
		}
	}
	var cumulative [5]int32
	var total int32
	ids := [5]int32{-1, -1, -1, -1, -1}
	for i, rate := range f[36:41] {
		if rate == 0 {
			continue
		}
		total += rate * 1000
		cumulative[i] = total
		ids[i] = f[31+i]
	}
	if total > 999999 {
		scale := 999999.9 / float64(total)
		for i, n := range cumulative {
			cumulative[i] = damageInt(float64(n) * scale)
		}
	}
	draw, ok := b.draw(0, 999999)
	if !ok {
		return false
	}
	if draw <= total {
		for i, n := range cumulative {
			if draw <= n {
				emit(23, ids[i])
				break
			}
		}
	}
	return true
}

func (w *World) makeEnemy(b *BattleRuntime, g character.PetFactory, index int, level, spread int32, now time.Time) (BattleActor, bool) {
	if g.Data == nil || g.Data.Enemies == nil || index < 0 || index >= len(g.Data.Enemies.Enemies) {
		return BattleActor{}, false
	}
	h, ok := w.npcs.Acquire(NPC{})
	if !ok {
		return BattleActor{}, false
	}
	g.Roll = b.roll
	enemy := g.NewBattleEnemy(index, level, spread, now)
	if enemy == nil {
		w.npcs.Release(h)
		return BattleActor{}, false
	}
	def := &g.Data.Enemies.Enemies[index]
	base := &g.Data.Enemies.Bases[def.Base]
	s := &BattleSpawn{BattleEnemy: enemy, Slot: h, Talk: def.Fields[45]}
	if !b.drawDrops(def, func(slot int, id int32) {
		item, ok := w.items.Acquire(OwnedItem{Slot: slot})
		if !ok {
			return
		}
		owned, _ := w.items.Lookup(item)
		owned.Item = character.NewItem(id, b.Created, g.Data, g.Config, b.roll)
		if owned.Item == nil {
			w.items.Release(item)
			return
		}
		s.Items[slot] = item
	}) {
		w.releaseSpawn(s)
		return BattleActor{}, false
	}
	return enemyActor(s, def, base), true
}

func enemyActor(s *BattleSpawn, def *resource.Enemy, base *resource.EnemyBase) BattleActor {
	enemy := s.BattleEnemy
	f, v := &base.Fields, enemy.Values
	s.baseCounter = f[27]
	a := BattleActor{Number: s.Slot.Number(), Spawn: s, AI: def.Fields[6], TwoActions: def.Fields[42] == 1,
		Enemy:  BattleView{Kind: 2, Image: f[29], Level: enemy.Level, HP: v[0], MaxHP: v[0], FP: v[1], MaxFP: v[1], Agility: v[4], Name: base.Name, Weapon: styleWeapon(def.Fields[9])},
		Values: v, Tribe: f[3], EffectiveTribe: f[3], Critical: f[26], Counter: f[27], Accuracy: f[12], Evasion: f[13], Job: f[9], enemyGold: f[24]}
	a.creditTag = def.Fields[41]
	copy(a.Elements[:], f[14:18])
	copy(a.resistances[:], f[18:24])
	copy(a.enemyTechs[:], f[35:45])
	return a
}

type WaveResult struct {
	Count        int
	MaximumLevel int32
}

type WaveEntry struct {
	Next     bool
	LevelOne func(string) bool
	Entered  func(*BattleActor) bool
}

func (w *World) SpawnWave(h Handle[BattleRuntime], g character.PetFactory, f resource.EncounterFormation, now time.Time, entry WaveEntry) (WaveResult, int) {
	var result WaveResult
	b, ok := w.Battle(h)
	if !ok || b.Type != 1 || !f.Available || g.Data == nil || g.Data.Enemies == nil {
		return result, -1
	}
	for i, index := range f.Enemies[:10] {
		a, ok := w.makeEnemy(b, g, index, f.Level, f.LevelRange, now)
		if !ok {
			continue
		}
		if a.Enemy.Level == 1 && entry.LevelOne != nil && !entry.LevelOne(a.Enemy.Name) {
			w.releaseSpawn(a.Spawn)
			return result, -1
		}
		slot, code := b.Insert(1, f.Positions[i], a)
		if code != 0 {
			w.releaseSpawn(a.Spawn)
			if entry.Next {
				code = 0
			}
			return result, code
		}
		if a.Spawn.Accounting > 0 {
			b.AccountingMode = 1
		}
		if entry.Entered != nil && !entry.Entered(&b.Roster[1][slot].Actor) {
			return result, -1
		}
		result.MaximumLevel = max(result.MaximumLevel, a.Enemy.Level)
		result.Count++
	}
	return result, 0
}
