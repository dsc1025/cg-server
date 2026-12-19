package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"strconv"
	"strings"
	"unicode/utf8"
)

func Numbers(op string, v ...int32) string {
	var b strings.Builder
	b.WriteString(op)
	for _, n := range v {
		b.WriteByte(' ')
		b.WriteString(protocol.Number(n))
	}
	b.WriteString(" \n")
	return b.String()
}
func prepared(s string, limit int) string {
	var b strings.Builder
	for len(s) > 0 && s[0] != 0 {
		r, n := utf8.DecodeRuneInString(s)
		if n == 1 && r == utf8.RuneError {
			break
		}
		part := s[:n]
		switch r {
		case '\n':
			part = "\\n"
		case ',':
			part = "\\c"
		case '|':
			part = "\\z"
		case '\\':
			part = "\\y"
		}
		if b.Len()+len(part) > limit {
			break
		}
		b.WriteString(part)
		s = s[n:]
	}
	return b.String()
}
func textPacket(op, text string) string { return op + " " + protocol.Escape(text) + " \n" }
func decimalFields(b *strings.Builder, values ...int32) {
	for _, n := range values {
		b.WriteString(strconv.FormatInt(int64(n), 10))
		b.WriteByte('|')
	}
}
func MapHeader(a *character.State, m *resource.Map, runtime int32) string {
	var config, seq, extended int32
	if a.MapID == 1 {
		config, seq = m.DungeonID, m.Sequence
	}
	if m.Extension != nil {
		extended = 1
	}
	return Numbers("GmNM", a.MapID, a.Floor, int32(m.Width), int32(m.Height), a.X, a.Y, config, seq, extended, int32(m.BGM), m.SourceFloor, runtime) + textPacket("TeD", prepared(m.Name, 255))
}
func EntryHeader(a *character.State, m *resource.Map, object, now, server, adjust int32, options [4]int32) string {
	return "hPUd successful  \n" + Numbers("PudO", object, now, server, adjust) + MapHeader(a, m, 256) + textPacket("HNP", fmt.Sprintf("%d|%d|%d|%d", options[0], options[1], options[2], options[3]))
}
func CharacterStatus(l *character.Login, d *resource.Data, maximum int, crystal bool) (string, error) {
	status, err := characterSummary(l, d, maximum, crystal)
	if err != nil {
		return "", err
	}
	return status + characterDetails(l), nil
}
func characterSummary(l *character.Login, d *resource.Data, maximum int, crystal bool) (string, error) {
	a, v := &l.State, &l.Status
	if a.Level < 0 || a.Level == math.MaxInt32 || len(a.Name) >= 32 || len(a.OwnTitle) >= 32 {
		return "", protocol.ErrFrame
	}
	next, ok := d.Progression.Experience(false, int(a.Level)+1, maximum)
	if !ok {
		return "", protocol.ErrFrame
	}
	var b strings.Builder
	decimalFields(&b, 1, a.HP, v.Values[0], a.ForcePoint, v.Values[1])
	for _, n := range v.Attributes {
		decimalFields(&b, n/100)
	}
	decimalFields(&b, v.Modifiers[13:16]...)
	decimalFields(&b, a.Exp, next, a.Level)
	decimalFields(&b, v.Values[2:]...)
	decimalFields(&b, v.Modifiers[2], v.Modifiers[1])
	for _, n := range v.Elements {
		decimalFields(&b, max(0, n))
	}
	decimalFields(&b, a.Gold, a.IndexOfEqTitle)
	b.WriteString(a.Name + "|" + a.OwnTitle + "|")
	if crystal {
		decimalFields(&b, a.Crystal)
	}
	if b.Len() >= 512 {
		return "", protocol.ErrFrame
	}
	return textPacket("aPc", b.String()), nil
}
func characterDetails(l *character.Login) string {
	a, v := &l.State, &l.Status
	var b strings.Builder
	decimalFields(&b, 1)
	decimalFields(&b, v.Modifiers[3:13]...)
	decimalFields(&b, a.DuelPoint, a.Injury, v.Tribe, a.Penalty, v.Special, a.FaceImageNumber, a.HaveSkillLimit, 100, v.Modifiers[16], v.Modifiers[17], 0, 0, 0, 0)
	return textPacket("UU", b.String())
}
func SkillSummary(l *character.Login, d *resource.Skills) (string, error) {
	return skillRange(l, d, 0, len(l.Skills))
}
func skillRange(l *character.Login, d *resource.Skills, first, end int) (string, error) {
	var b strings.Builder
	for slot := first; slot < end; slot++ {
		skill := l.Skills[slot]
		index, ok := d.SkillIndex[skill.ID]
		if !ok {
			fmt.Fprintf(&b, "%d|||||||||||", slot)
			continue
		}
		def := d.Skills[index]
		f := def.Fields
		var next, kind int32
		if exp, ok := d.Experience[f[8]]; ok {
			switch {
			case skill.Level < 0:
				next = -1
			case int(skill.Level) >= len(exp):
				next = 99999999
			default:
				next = exp[skill.Level]
			}
		}
		cost := f[9]
		if cost > 2 && l.State.JobAncestry != 0 && l.State.JobAncestry == f[16] {
			cost = 1
		}
		switch f[2] {
		case 2:
			kind = f[10] + 1
		case 4:
			kind = 5
		}
		start := b.Len()
		decimalFields(&b, int32(slot), skill.ID)
		b.WriteString(def.Name + "|")
		decimalFields(&b, skill.Level, skill.Experience, d.Limit(skill.ID, l.State.MainJob), next, cost, skill.Sequence, kind, max(1, 100-skill.ExperienceAdjustment))
		if b.Len()-start >= 256 {
			return "", protocol.ErrFrame
		}
	}
	if b.Len() > 4094 {
		return "", protocol.ErrFrame
	}
	if b.Len() == 0 {
		return "", nil
	}
	return textPacket("cNE", b.String()), nil
}
func jobPacket(l *character.Login, d *resource.Data) (string, error) {
	var job string
	if i, ok := d.Skills.JobIndex[l.State.MainJob]; ok {
		j := d.Skills.Jobs[i]
		if len(j.Names[0]) > 63 {
			return "", protocol.ErrFrame
		}
		job = "jv " + protocol.Number(j.Fields[1]) + " " + protocol.Escape(j.Names[0]) + " \n"
	}
	return job, nil
}
func EntrySkills(l *character.Login, d *resource.Data) (string, error) {
	job, err := jobPacket(l, d)
	if err != nil {
		return "", err
	}
	summary, err := SkillSummary(l, d.Skills)
	if err != nil {
		return "", err
	}
	titles, err := titlePacket(l, d)
	if err != nil {
		return "", err
	}
	return job + summary + titles, nil
}
func titlePacket(l *character.Login, d *resource.Data) (string, error) {
	var b strings.Builder
	for _, v := range l.Titles {
		entry := "|||"
		if name, ok := d.Growth.Titles[v.ID]; ok && v.ID >= 0 {
			entry = fmt.Sprintf("%s|%d|%d|", prepared(name, 255), v.Maker, v.ID)
		}
		if len(entry) >= 256 {
			return "", protocol.ErrFrame
		}
		if b.Len()+len(entry) > 2046 {
			break
		}
		b.WriteString(entry)
	}
	return textPacket("Sc", strings.TrimSuffix(b.String(), "|")), nil
}
