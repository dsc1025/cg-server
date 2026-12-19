package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

func knowsRecipe(a *character.State, id int32) bool {
	return uint32(id) < 2048 && a.Recipes[id>>5]&(1<<(id&31)) != 0
}

func recipeCost(rank, level int32) int32 {
	return int32((1 - float64(level-1)*0.05) * float64(rank*20))
}

func (s *server) receiveRecipes(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	l, d := &v.login, s.cfg.data
	requested := protocol.Integer(protocol.Field(q.fields, 1))
	slot := requested % 100
	if requested < 0 || int(slot) >= len(l.Skills) || d.Crafting == nil || d.Skills == nil {
		return handled, nil
	}
	skill := l.Skills[slot]
	if skill.ID < 0 {
		return handled, nil
	}
	level := min(skill.Level, d.Skills.Limit(skill.ID, l.State.MainJob))
	extra := map[int32]bool{}
	if requested >= 100 {
		limit := s.cfg.primary.Integer("maxcraftskilllevel", 11)
		if limit < 0 {
			limit = 11
		}
		level = min(level+1, limit, 30)
		for _, tech := range d.Skills.Techs {
			f := tech.Fields
			if f[2] == skill.ID && f[3] == level {
				extra[f[10]], extra[f[11]] = true, true
			}
		}
	}
	var b strings.Builder
	for _, recipe := range d.Crafting.Recipes {
		f := recipe.Fields
		if f[2] != skill.ID || !knowsRecipe(&l.State, f[0]) && !extra[f[0]] {
			continue
		}
		var name, desc string
		rank, available := int32(-1), 0
		if t := s.template(f[1]); t != nil {
			rank = t.Fields[11]
			name, desc = prepared(t.Text[0], 511), prepared(d.Messages[t.Fields[58]], 511)
		}
		if rank <= level {
			available = 1
		}
		fmt.Fprintf(&b, "%d|%d|%d|%s|%s|%d|%d|", f[0], rank, f[1], name, desc, recipeCost(rank, level), available)
		for i, id := range f[4:9] {
			name = ""
			if t := s.template(id); t != nil {
				name = prepared(t.Text[0], 511)
			}
			fmt.Fprintf(&b, "%d|%s|%d|", id, name, f[9+i])
		}
	}
	if b.Len() == 0 {
		return handled, nil
	}
	return handled, []byte(textPacket("xmgQ "+protocol.Number(int32(slot)), b.String()))
}
