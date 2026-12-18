package resource

import "strings"

var titleTypes = [...]string{"ITEM",
	"EQUIPITEM",
	"EQUIPEVENT",
	"FAME",
	"FIXFAME",
	"SKILL",
	"VITAL",
	"STR",
	"TGH",
	"QUICK",
	"MAGIC",
	"STAMINA",
	"DEX",
	"INTELLIGENCE",
	"JOB",
	"LUCK",
	"CRITICAL",
	"COUNTER",
	"HITRATE",
	"AVOID",
	"DEADCOUNT",
	"DAMEGECOUNT",
	"KILLPETCOUNT",
	"GOLD",
	"LOGINCOUNT",
	"TALKCOUNT",
	"GETPETCOUNT",
	"SENDMAILCOUNT",
	"MERGEITEMCOUNT",
	"WALKCOUNT",
	"DEADPETCOUNT",
	"RESURRECTPETCOUNT",
	"HEALPETCOUNT",
	"CAPTURECOUNT",
	"DUELPOINT",
	"MAXHP",
	"MAXFORCEPOINT",
	"ATTACK",
	"DEFENCE",
	"AGILITY",
	"MAGICPOWER",
	"RECOVERY",
	"MAXHP",
	"MAXHP",
	"BASEBASEIMAGENUMBER",
	"FIXCRITICAL",
	"FIXCOUNTER",
	"FIXHITRATE",
	"FIXAVOID",
	"ENDFLG"}

type Condition struct {
	Kind, Operator int
	Args           []int32
}
type TitleRule struct {
	ID              int32
	Equipment, Fame bool
	Conditions      []Condition
}
type Growth struct {
	Titles map[int32]string
	Rules  []TitleRule
	Rides  map[int32][2]int32
}

func titleRule(line string) (TitleRule, bool) {
	v := TitleRule{ID: -1}
	for i, raw := range strings.Split(line, ",") {
		if i >= 20 {
			return v, false
		}
		s := strings.ToUpper(clip(raw, 255))
		if strings.HasPrefix(s, "TITLE") {
			_, id, ok := strings.Cut(s, "=")
			if !ok {
				return v, false
			}
			v.ID = decimal(id)
			v.Conditions = append(v.Conditions, Condition{Kind: -1, Operator: -1})
			continue
		}
		n := strings.IndexAny(s, "<=>")
		if n < 0 {
			return v, false
		}
		c := Condition{Kind: -1, Operator: -1}
		for j, key := range titleTypes {
			if strings.HasPrefix(s, key) {
				c.Kind = j
				break
			}
		}
		if c.Kind < 0 {
			return v, false
		}
		if c.Kind == 2 {
			v.Equipment = true
		}
		if c.Kind == 3 || c.Kind == 4 {
			v.Fame = true
		}
		ops := [...]string{"<=", ">=", "<>", ">", "<", "="}
		for j, op := range ops {
			if strings.HasPrefix(s[n:], op) {
				if j >= 3 && strings.ContainsAny(s[n+1:], "<=>") {
					return v, false
				}
				c.Operator = j
				n += len(op)
				break
			}
		}
		for j, val := range strings.Split(s[n:], "|") {
			if j >= 20 {
				return v, false
			}
			c.Args = append(c.Args, decimal(clip(val, 63)))
		}
		v.Conditions = append(v.Conditions, c)
	}
	return v, v.ID != -1
}
func (d *Data) growth() Growth {
	g := Growth{Titles: map[int32]string{}, Rides: map[int32][2]int32{}}
	rows(d.Raw("titlenamefile"), func(f []string) {
		id := decimal(f[0])
		if _, ok := g.Titles[id]; !ok && len(f) > 1 {
			name := f[1]
			if len(f) > 2 && strings.TrimSpace(f[2]) != "" {
				name = f[2]
			}
			g.Titles[id] = clip(name, 31)
		}
	})
	rows(d.Raw("ridepetfile"), func(f []string) {
		id := decimal(f[0])
		if _, ok := g.Rides[id]; !ok && len(f) >= 3 {
			g.Rides[id] = [2]int32{decimal(f[1]), decimal(f[2])}
		}
	})
	var block bool
	var text string
	lines(d.Raw("titleconfigfile"), func(line string) {
		if line == "" || line[0] == '#' {
			return
		}
		var b strings.Builder
		for i := 0; i < len(line); i++ {
			c := line[i]
			if c == 92 {
				i++
				if i >= len(line) {
					break
				}
				c = line[i]
				if c == '\t' {
					c = ' '
				}
			} else if c == ' ' || c == '\t' {
				continue
			}
			b.WriteByte(c)
		}
		s := b.String()
		if strings.HasPrefix(s, "{") {
			block = true
			text = ""
			return
		}
		if strings.HasPrefix(s, "}") {
			if !block {
				return
			}
			block = false
			s = text
			text = ""
		}
		if block {
			if text != "" && !strings.HasSuffix(text, ",") {
				text += ","
			}
			text += s
			if len(text) > 1023 {
				block = false
				text = ""
			}
			return
		}
		if v, ok := titleRule(s); ok {
			g.Rules = append(g.Rules, v)
		}
	})
	return g
}
func (g Growth) Speed(image, level int32) int32 {
	v, ok := g.Rides[image]
	if !ok {
		return -1
	}
	return v[0] + ((v[1]-v[0])*(max(1, min(10, level))-1)+5)/9
}
