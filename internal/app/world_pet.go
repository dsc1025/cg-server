package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"strings"
)

func petStatus(l *character.Login, slot int, d *resource.Data, maximum int) (string, error) {
	status, err := petSummary(l, slot, d, maximum)
	if err != nil {
		return "", err
	}
	return status + petDetails(l, slot), nil
}
func petSummary(l *character.Login, slot int, d *resource.Data, maximum int) (string, error) {
	payload, err := petSummaryPayload(l, slot, d, maximum)
	if err != nil {
		return "", err
	}
	return textPacket("IsSy "+protocol.Number(int32(slot)), payload), nil
}
func petSummaryPayload(l *character.Login, slot int, d *resource.Data, maximum int) (string, error) {
	p := l.Pets[slot]
	if slot < 0 || slot >= 5 || p == nil || p.Fields[0] != 3 {
		return "", protocol.ErrFrame
	}
	f, v := &p.Fields, &p.Status
	if f[8] < 0 || f[8] == math.MaxInt32 || len(p.Text[0]) >= 32 || len(p.Text[1]) >= 32 {
		return "", protocol.ErrFrame
	}
	next, ok := d.Progression.Experience(false, int(f[8])+1, maximum)
	if !ok {
		return "", protocol.ErrFrame
	}
	var b strings.Builder
	decimalFields(&b, 1, f[1], f[17], f[9], v.Values[0], f[10], v.Values[1], f[41], next, f[8])
	decimalFields(&b, v.Values[2:]...)
	decimalFields(&b, p.Loyalty)
	for _, element := range v.Elements {
		decimalFields(&b, max(0, element))
	}
	var named int32
	if p.Text[2] == "" || p.Text[2] == l.State.CDKey {
		named = 1
	}
	decimalFields(&b, f[52], named)
	b.WriteString(p.Text[0] + "|" + p.Text[1] + "|")
	decimalFields(&b, f[70], f[38])
	return b.String(), nil
}
func petDetails(l *character.Login, slot int) string {
	p := l.Pets[slot]
	n := protocol.Number(int32(slot))
	var b strings.Builder
	b.WriteString(petDetailPrefix(l, slot, 1))
	decimalFields(&b, p.Weight, p.Capacity, 5)
	return textPacket("AU "+n, b.String())
}
func petDetailPrefix(l *character.Login, slot int, mask int32) string {
	p := l.Pets[slot]
	f, v := &p.Fields, &p.Status
	var b strings.Builder
	b.WriteString(protocol.Number(mask) + "|")
	for _, value := range f[11:16] {
		decimalFields(&b, value/100)
	}
	decimalFields(&b, v.Modifiers[3:13]...)
	decimalFields(&b, l.State.PetSequences[slot])
	return b.String()
}
func petSkills(l *character.Login, slot int, d *resource.Data, roll resource.Random) (string, error) {
	p := l.Pets[slot]
	if p == nil || slot < 0 || slot >= 5 {
		return "", protocol.ErrFrame
	}
	rate, err := l.PetCostRate(d, roll)
	if err != nil {
		return "", err
	}
	var b strings.Builder
	for i, id := range p.Skills {
		index, ok := d.Skills.TechIndex[id]
		if !ok {
			continue
		}
		t := &d.Skills.Techs[index]
		f := t.Fields
		start := b.Len()
		decimalFields(&b, int32(i), id)
		b.WriteString(t.Text[0] + "|" + d.Messages[f[1]] + "|")
		decimalFields(&b, character.PetSkillCost(f[8], rate), f[4], f[5], p.Sequences[i])
		if b.Len()-start >= 1024 || b.Len() > 4094 {
			return "", protocol.ErrFrame
		}
	}
	if b.Len() == 0 {
		return "", nil
	}
	return textPacket("OBee "+protocol.Number(int32(slot)), b.String()), nil
}

type petRecord func(*character.Pet, int) (string, error)

func entryPets(l *character.Login, d *resource.Data, maximum int, roll resource.Random, record petRecord) (string, error) {
	var out strings.Builder
	for i := 0; i < 5; i++ {
		p := l.Pets[i]
		if p == nil {
			continue
		}
		status, err := petStatus(l, i, d, maximum)
		if err != nil {
			return "", err
		}
		skills, err := petSkills(l, i, d, roll)
		if err != nil {
			return "", err
		}
		out.WriteString(status)
		out.WriteString(skills)
		for j := range p.Equipment {
			v, err := record(p, j)
			if err != nil {
				return "", err
			}
			if len(v) >= 512 {
				return "", protocol.ErrFrame
			}
			out.WriteString(textPacket("iKe "+protocol.Number(int32(i)), v))
		}
		if p.Fields[42] > 0 {
			out.WriteString(Numbers("sA", int32(i), p.Fields[42]))
		}
	}
	return out.String(), nil
}
