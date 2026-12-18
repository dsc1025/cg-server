package resource

import (
	"fmt"
	"gopkg.in/yaml.v3"
	"slices"
	"strings"
	"unicode/utf8"
)

type Job struct {
	Names  [2]string
	Fields [76]int32
}
type Skill struct {
	Name   string
	Fields [18]int32
	Jobs   map[int32]int32
	Techs  []int
}
type Ancestry struct {
	Name   string
	Fields [16]int32
}
type Tech struct {
	Text           [3]string
	Fields         [12]int32
	Skill, Handler int
	Type           int32
	Parameters     [10]int32
}
type SkillExperience struct {
	ID     int32
	Values []int32
}
type Skills struct {
	ExperienceRows                  []SkillExperience
	ShortExperience                 int
	Jobs                            []Job
	Skills                          []Skill
	Techs                           []Tech
	Ancestry                        []Ancestry
	JobIndex, SkillIndex, TechIndex map[int32]int
	Experience, Groups              map[int32][]int32
	Passive                         []int32
}

func (c *Skills) MissingJobs() int {
	missing := 0
	for _, a := range c.Ancestry {
		for _, id := range a.Fields[1:6] {
			if _, ok := c.JobIndex[id]; id != -1 && !ok {
				missing++
			}
		}
	}
	return missing
}
func (c *Skills) Family(id int32) (Ancestry, bool) {
	for _, a := range c.Ancestry {
		if a.Fields[0] == id {
			return a, true
		}
	}
	return Ancestry{}, false
}
func (c *Skills) IsPassive(id int32) bool { _, ok := slices.BinarySearch(c.Passive, id); return ok }
func (c *Skills) InGroup(group, id int32) bool {
	_, ok := slices.BinarySearch(c.Groups[group], id)
	return ok
}
func (c *Skills) Limit(skill, job int32) int32 {
	if _, ok := c.JobIndex[job]; !ok {
		return 0
	}
	i, ok := c.SkillIndex[skill]
	if !ok {
		return 0
	}
	s := c.Skills[i]
	if v, ok := s.Jobs[job]; ok {
		return v
	}
	return s.Fields[3]
}
func clip(s string, n int) string {
	if len(s) <= n {
		return s
	}
	for n > 0 && !utf8.RuneStart(s[n]) {
		n--
	}
	return s[:n]
}
func fill(v []int32, n int32) {
	for i := range v {
		v[i] = n
	}
}
func columns(f []string, dst []int32) {
	for i, s := range f[:min(len(f), len(dst))] {
		if s != "" {
			dst[i] = decimal(s)
		}
	}
}
func rows(raw string, size int, fn func([]string)) {
	lines(raw, size, func(line string) {
		if line != "" && line[0] != '#' {
			fn(strings.Split(line, "\t"))
		}
	})
}
func (d *Data) loadSkills(levels int) error {
	if levels < 0 || levels > 128 {
		return fmt.Errorf("invalid skill levels %d", levels)
	}
	c := &Skills{JobIndex: map[int32]int{}, SkillIndex: map[int32]int{}, TechIndex: map[int32]int{}, Experience: map[int32][]int32{}, Groups: map[int32][]int32{}}
	var j Job
	fill(j.Fields[:9], -1)
	rows(strings.TrimPrefix(d.Raw("jobsfile"), "\ufeff"), 512, func(f []string) {
		if len(f) < 2 {
			return
		}
		columns(f[2:], j.Fields[:32])
		if len(f) > 34 {
			columns(f[34:], j.Fields[71:])
		}
		if len(f) < 39 {
			return
		}
		j.Names = [2]string{clip(f[0], 63), clip(f[1], 63)}
		if id := j.Fields[0]; id >= 0 {
			c.JobIndex[id] = len(c.Jobs)
		}
		c.Jobs = append(c.Jobs, j)
		j = Job{}
		fill(j.Fields[:9], -1)
	})
	first := map[int32]int{}
	var s Skill
	reset := func() { s = Skill{Jobs: map[int32]int32{}}; fill(s.Fields[:], -1); clear(s.Fields[11:15]) }
	reset()
	rows(d.Raw("skillfile"), 256, func(f []string) {
		s.Name = clip(f[0], 63)
		columns(f[1:], s.Fields[:])
		if len(f) < 19 {
			return
		}
		id := s.Fields[0]
		if _, ok := first[id]; !ok {
			first[id] = len(c.Skills)
		}
		if id >= 0 {
			c.SkillIndex[id] = len(c.Skills)
		}
		c.Skills = append(c.Skills, s)
		reset()
	})
	// The C loader counts all rows but advances its write position only for complete rows.
	pos := 0
	rows(d.Raw("skillexpfile"), 1024, func(f []string) {
		c.ExperienceRows = append(c.ExperienceRows, SkillExperience{-1, make([]int32, levels)})
		r := &c.ExperienceRows[pos]
		r.ID = decimal(f[0])
		for i, v := range f[1:min(len(f), levels+1)] {
			r.Values[i] = decimal(v)
		}
		if len(f) > levels {
			pos++
		} else {
			c.ShortExperience++
		}
	})
	for _, r := range c.ExperienceRows {
		if _, exists := c.Experience[r.ID]; !exists && r.ID >= 0 {
			c.Experience[r.ID] = r.Values
		}
	}
	var a Ancestry
	fill(a.Fields[:], -1)
	rows(d.Raw("jobs_ancestryfile"), 256, func(f []string) {
		columns(f[1:], a.Fields[:])
		if len(f) < 17 {
			return
		}
		n := 0
		for n < len(f[0]) {
			w := 1
			if f[0][n] >= 128 {
				w++
			}
			if n+w > min(63, len(f[0])) {
				break
			}
			n += w
		}
		a.Name = f[0][:n]
		c.Ancestry = append(c.Ancestry, a)
		fill(a.Fields[:], -1)
	})
	rows(d.Raw("skilllvfile"), 256, func(f []string) {
		if len(f) < 4 {
			return
		}
		i, ok := first[decimal(f[1])]
		if !ok {
			return
		}
		job := decimal(f[2])
		jobs := c.Skills[i].Jobs
		if _, dup := jobs[job]; !dup && job != -1 && len(jobs) < len(c.Jobs) {
			jobs[job] = decimal(f[3])
		}
	})
	c.tech(d.Raw("techfile"))
	for _, k := range []string{"skillgroupfile", "passivefile"} {
		root, e := ParseYAML(k, d.files[k])
		if e != nil {
			return e
		}
		if root == nil || root.Kind != yaml.MappingNode {
			continue
		}
		for i := 0; i < len(root.Content); i += 2 {
			key, seq := root.Content[i], root.Content[i+1]
			if seq.Kind != yaml.SequenceNode {
				if k == "passivefile" && key.Value == "PassiveSkill" {
					break
				}
				continue
			}
			var ids []int32
			for _, node := range seq.Content {
				id, ok := Integer(node)
				if !ok || id < 0 {
					continue
				}
				if _, exists := c.SkillIndex[id]; exists || k == "passivefile" {
					ids = append(ids, id)
				}
			}
			slices.Sort(ids)
			if k == "passivefile" {
				if key.Value == "PassiveSkill" {
					c.Passive = slices.Compact(ids)
					break
				}
			} else if id, ok := Integer(key); ok && id >= 0 {
				c.Groups[id] = slices.Compact(ids)
			}
		}
	}
	d.Skills = c
	return nil
}
