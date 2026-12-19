package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
	"strings"
	"unicode/utf8"
)

func shortField(v string, maxBytes int) string {
	if len(v) <= maxBytes {
		return v
	}
	for maxBytes > 0 && !utf8.RuneStart(v[maxBytes]) {
		maxBytes--
	}
	return v[:maxBytes]
}
func techText(t *resource.Tech, d *resource.Data, active []int32, client int, labels map[int32]string) (string, string) {
	name, desc := t.Text[0], d.Messages[t.Fields[1]]
	for _, id := range active {
		for i := range d.Crafting.Suits {
			s := &d.Crafting.Suits[i]
			f := s.Fields
			if f[0] != id || !(f[2] == 0 && f[3] == t.Fields[2] || f[2] == 1 && f[3] == t.Fields[0]) {
				continue
			}
			var annotation string
			if f[1] == 0 {
				annotation = fmt.Sprintf(labels[547], f[4], s.Text[2])
			} else {
				entries := strings.Split(s.Text[1], ",")
				index := 0
				if f[2] == 0 {
					index = int(t.Fields[3]) - 1
				}
				if index < 0 || index >= len(entries) {
					continue
				}
				other, _ := strconv.ParseInt(strings.TrimSpace(entries[index]), 10, 32)
				j, ok := d.Skills.TechIndex[int32(other)]
				if !ok || other == -1 {
					continue
				}
				annotation = fmt.Sprintf(labels[548], f[4], name, d.Skills.Techs[j].Text[0])
			}
			if f[1] == 0 || f[1] == 1 {
				name += strings.Repeat(" ", max(0, 16-len(name))) + labels[994]
			}
			if client == 1 {
				desc += "\n" + annotation
			} else {
				desc += "(" + annotation + ")"
			}
			return shortField(name, 127), shortField(desc, 127)
		}
	}
	return shortField(name, 127), shortField(desc, 127)
}
func TechPackets(l *character.Login, d *resource.Data, capacity, client int, labels map[int32]string) (string, error) {
	return techPackets(l, d, capacity, client, labels, -1)
}
func techPackets(l *character.Login, d *resource.Data, capacity, client int, labels map[int32]string, only int32) (string, error) {
	return techSelection(l, d, capacity, client, labels, only, -1)
}

func techSelection(l *character.Login, d *resource.Data, capacity, client int, labels map[int32]string, only int32, single int) (string, error) {
	if capacity < 1 {
		return "", protocol.ErrFrame
	}
	var out strings.Builder
	for slot, s := range l.Skills {
		if s.ID == -1 || only != -1 && s.ID != only || single >= 0 && slot != single {
			continue
		}
		var b strings.Builder
		limit := d.Skills.Limit(s.ID, l.State.MainJob)
		half := l.State.JobAncestry == -1
		var kind int32
		if i, ok := d.Skills.SkillIndex[s.ID]; ok {
			f := d.Skills.Skills[i].Fields
			kind = f[2]
			half = uint32(f[16])-200 > 0x117 && f[16] != 1010 && f[16] != 0 && l.State.JobAncestry == f[16]
		}
		for _, id := range s.DisplayTechs(d.Skills, l.State.MainJob, capacity) {
			if id == -1 {
				break
			}
			i, ok := d.Skills.TechIndex[id]
			if !ok {
				continue
			}
			t := &d.Skills.Techs[i]
			f := t.Fields
			cost := f[8]
			if half && cost != 1 {
				cost = max(0, cost/2)
			}
			available := f[3] <= limit
			if kind == 4 {
				available = available && f[3] <= l.RidingLevel()
			} else if kind != 2 {
				available = available && (f[3]*5-5)*2 <= min(l.State.Level, l.Status.LevelLimit)
			}
			var enabled int32
			if available {
				enabled = 1
			}
			name, desc := techText(t, d, l.Status.Suits, client, labels)
			b.WriteString(name + "|" + desc + "|")
			decimalFields(&b, enabled, cost, f[4], f[3]<<12|f[5])
			if b.Len() > 4094 {
				return "", protocol.ErrFrame
			}
		}
		out.WriteString("Rspn " + protocol.Number(int32(slot)) + " " + protocol.Escape(b.String()) + " \n")
	}
	return out.String(), nil
}
