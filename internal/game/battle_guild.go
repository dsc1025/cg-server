package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

type GuildGuardian struct {
	Active            bool
	DisplaySlot, Type int
	Name              string
	Fields            [35]int32
}

type guildEntry struct {
	guild   *[3]GuildGuardian
	chances [4]int32
}

type battleGuardians struct {
	active  [2]*GuildGuardian
	world   *World
	factory character.PetFactory
	next    func() uint32
	entries [2][5]guildEntry
}

func (w *World) BindBattleResources(h Handle[BattleRuntime], factory character.PetFactory, next func() uint32) {
	if b, ok := w.Battle(h); ok && b.guardians == nil {
		b.selection = next
		b.guardians = &battleGuardians{world: w, factory: factory, next: next}
	}
}

func (g *battleGuardians) draw(n uint32) int {
	return selectionIndex(g.next, n)
}

func selectionIndex(next func() uint32, n uint32) int {
	for {
		product := uint64(next()) * uint64(n)
		if uint32(product) >= -n%n {
			return int(product >> 32)
		}
	}
}

func (b *BattleRuntime) enterGuild(side, slot int) bool {
	g := b.guardians
	if g == nil {
		return true
	}
	entry := &g.entries[side][slot]
	if b.SkillFlags&16 == 0 {
		*entry = guildEntry{chances: [4]int32{-1, -1, -1, -1}}
		return true
	}
	l := b.Roster[side][slot].Actor.Player
	if l == nil {
		return false
	}
	guild := g.world.GuildGuardians[l.State.GuildID]
	pending := *entry
	pending.guild = guild
	blocked := b.Type == 2 || b.SideKind[side^1] != 1
	if !blocked && b.Round >= 2 {
		for i := 0; i < 10; i++ {
			a := &b.Roster[side^1][i].Actor
			if a.Number >= 0 && a.Enemy.Level == 1 {
				blocked = true
				break
			}
		}
	}
	for i := 0; i < 3; i++ {
		if guild == nil || !guild[i].Active {
			pending.chances[i] = -1
			continue
		}
		beast := &guild[i]
		if g.factory.Data == nil {
			return false
		}
		def, ok := g.factory.Data.Guild.Base[beast.Fields[0]]
		if !ok {
			return false
		}
		if def[4] == -1 {
			pending.chances[i] = -1
			continue
		}
		if b.Round < 2 {
			pending.chances[i] = 0
			continue
		}
		if blocked || pending.chances[i] == -1 {
			continue
		}
		if beast.Type < 1 || beast.Type > 3 {
			return false
		}
		value := l.State.MonsterCloseness[beast.Type-1] / 100
		if l.State.OtherFlags&1 != 0 {
			value = 12800
		}
		pending.chances[i] = max(pending.chances[i], value, 0)
	}
	if b.Round < 2 {
		pending.chances[3] = 0
	}
	*entry = pending
	return true
}

func (b *BattleRuntime) ChargeGuardian(position int) bool {
	if position < 0 || position >= 20 || b.guardians == nil {
		return false
	}
	chances := &b.guardians.entries[position/10][position%5].chances
	var rooms []int
	for i := 0; i < 3; i++ {
		if chances[i] >= 0 {
			rooms = append(rooms, i)
		}
	}
	if len(rooms) == 0 {
		if chances[3] >= 0 {
			chances[3] = 12800
		}
		return true
	}
	if len(rooms) == 1 {
		chances[rooms[0]] = 12800
		return true
	}
	index, ok := b.draw(0, int32(len(rooms)-1))
	if !ok {
		return false
	}
	chances[rooms[index]] = 12800
	return true
}

type guardianChoice struct {
	slot, room int
	beast      *GuildGuardian
}

func (g *battleGuardians) selectGuardian(side int) (guardianChoice, bool) {
	var eligible []int
	for slot, entry := range g.entries[side] {
		for room, value := range entry.chances {
			if int32(g.draw(12800)) < value {
				eligible = append(eligible, slot*4+room)
			}
		}
	}
	if len(eligible) == 0 {
		return guardianChoice{}, false
	}
	pick := eligible[0]
	if len(eligible) > 1 {
		pick = eligible[g.draw(uint32(len(eligible)))]
	}
	c := guardianChoice{slot: pick / 4, room: pick % 4}
	if c.room == 3 {
		return c, true
	}
	guild := g.entries[side][c.slot].guild
	if guild != nil {
		for i := range guild {
			if guild[i].Active && guild[i].DisplaySlot == c.room+1 {
				c.beast = &guild[i]
				return c, true
			}
		}
	}
	return guardianChoice{}, false
}

func (g *battleGuardians) consume(side int, c guardianChoice) {
	entry := &g.entries[side][c.slot]
	if c.room == 3 {
		entry.chances[3] = 0
		return
	}
	for i := range g.entries[side] {
		if g.entries[side][i].guild == entry.guild {
			g.entries[side][i].chances[c.room] = -1
		}
	}
}

func (g *battleGuardians) source(beast *GuildGuardian, d *resource.Data) (int, int32, int32, bool) {
	if d == nil || d.Enemies == nil {
		return 0, 0, 0, false
	}
	var id, lo, hi int32
	if beast == nil {
		draw := g.draw(100)
		i := 0
		for _, limit := range [...]int{10, 20, 40, 60, 80} {
			if draw >= limit {
				i++
			}
		}
		id, lo, hi = int32(305600+i), 50, 60
		if i == 0 {
			hi = 50
		} else if i == 1 {
			lo, hi = 10, 10
		}
	} else {
		def, ok := d.Guild.Base[beast.Fields[0]]
		rank := int(beast.Fields[1])
		if !ok || rank < 0 || rank >= d.Guild.RankCount {
			return 0, 0, 0, false
		}
		id, lo = def[4], 25
		if rank < len(d.Guild.Ranks) {
			r := d.Guild.Ranks[rank]
			if r[2] > 0 {
				lo = r[1] * beast.Fields[7] / r[2]
			}
		}
		hi = lo
	}
	idx, ok := d.Enemies.Last[id]
	return idx, lo, hi, ok && id >= 0 && idx >= 0 && idx < len(d.Enemies.Enemies)
}
