package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

type Title struct {
	ID, Maker int32
	Text      string
}
type Login struct {
	substitute                *Login
	restored                  bool
	State                     State
	Skills                    []Skill
	Titles                    [48]Title
	Items                     []*Item
	Bank, House               map[int]*Item
	Pets, BankPets, HousePets map[int]*Pet
	Status                    Status
	Effects                   [3]int32
}

func (l *Login) Restore(d *resource.Data, p config.Primary) error {
	if l.restored {
		return nil
	}
	if d == nil || d.Skills == nil || d.Crafting == nil || len(l.Skills) < 1 {
		return ErrStatus
	}
	r, err := ReadStatRules(p)
	if err != nil {
		return err
	}
	for i := range l.Titles {
		id, maker := l.State.Titles[i], l.State.TitleMakerIDs[i]
		if id == -1 {
			maker = -1
		}
		l.Titles[i] = Title{id, maker, d.Growth.Titles[id]}
	}
	capTech := min(p.Integer("maxtechlevel", 11), 30)
	if capTech < 0 {
		capTech = 11
	}
	if capTech == 0 {
		return ErrStatus
	}
	for i := range l.Skills {
		skill := &l.Skills[i]
		skill.Techs = nil
		if skill.ID < 0 {
			continue
		}
		limit := d.Skills.Limit(skill.ID, l.State.MainJob)
		if index, ok := d.Skills.SkillIndex[skill.ID]; ok && l.State.RankDownFlags != 0 {
			switch {
			case limit < 1:
				skill.ID = -1
				continue
			case skill.Level < 1:
				skill.Level = 1
			case skill.Level > limit:
				skill.Level = limit
				if exp, found := d.Skills.Experience[d.Skills.Skills[index].Fields[8]]; found {
					skill.Experience = -1
					if int(limit) <= len(exp) {
						skill.Experience = exp[limit-1]
					}
				}
			}
		}
		if int32(i) < l.State.HaveSkillLimit {
			skill.techs(d.Skills, limit, int(capTech), nil)
		}
	}
	image := l.State.OriginalImageNumber
	if image < 1 {
		image = l.State.BaseBaseImageNumber
	}
	if l.State.RenewalFlags == 0 && image >= 105000 && image < 105500 {
		image -= 5000
	} else if l.State.RenewalFlags == 1 && image >= 100000 && image < 100500 {
		image += 5000
	}
	l.State.OriginalImageNumber, l.State.BaseBaseImageNumber = image, image
	if err := l.recalculate(d, p, r); err != nil {
		return err
	}
	l.restored = true
	return nil
}

func (l *Login) Recalculate(d *resource.Data, p config.Primary) error {
	if d == nil || d.Skills == nil || d.Crafting == nil {
		return ErrStatus
	}
	r, err := ReadStatRules(p)
	if err != nil {
		return err
	}
	return l.recalculate(d, p, r)
}

func (l *Login) recalculate(d *resource.Data, p config.Primary, r StatRules) error {
	if err := l.recalculateOwner(d, p, r); err != nil {
		return err
	}
	for _, pet := range l.Pets {
		if err := pet.restore(l, d, r, p); err != nil {
			return err
		}
	}
	return nil
}

func (l *Login) RecalculateOwner(d *resource.Data, p config.Primary) error {
	if d == nil || d.Skills == nil || d.Crafting == nil {
		return ErrStatus
	}
	r, err := ReadStatRules(p)
	if err != nil {
		return err
	}
	return l.recalculateOwner(d, p, r)
}

func (l *Login) recalculateOwner(d *resource.Data, p config.Primary, r StatRules) error {
	status, err := l.State.restoreStatus(l.Items, d.Skills, d.Crafting.Suits, r, l.substitute)
	if err != nil {
		return err
	}
	l.Status = status
	for i := range l.Skills {
		l.Skills[i].ExperienceAdjustment, l.Skills[i].CostAdjustment = 0, 0
	}
	var ids [8]int32
	var enabled [8]bool
	for i, item := range l.Items {
		if item == nil {
			continue
		}
		f := item.Fields
		if i < 8 {
			ids[i], enabled[i] = f[0], item.Enabled
		}
		if !item.Participating || f[45] != 1 && f[45] != 2 && f[45] != 24 {
			continue
		}
		if _, ok := d.Skills.SkillIndex[f[46]]; !ok && f[45] != 24 {
			continue
		}
		for j := range l.Skills {
			skill := &l.Skills[j]
			if skill.ID < 0 {
				continue
			}
			if f[45] == 24 {
				if d.Skills.InGroup(f[46], skill.ID) {
					skill.CostAdjustment += f[47]
				}
				continue
			}
			if skill.ID != f[46] {
				continue
			}
			if f[45] == 1 {
				skill.ExperienceAdjustment += f[47]
			} else {
				skill.CostAdjustment += f[47]
			}
			break
		}
	}
	l.Effects = d.Appearance.Effects(int(p.Integer("useheadcoverlist", 0)), ids, enabled)
	return nil
}
func (s *Skill) techs(defs *resource.Skills, limit int32, capacity int, owner *State) {
	var selected []int
	for i, t := range defs.Techs {
		f := t.Fields
		if f[2] != s.ID || f[3] > s.Level {
			continue
		}
		if len(selected) == capacity {
			selected = selected[:capacity-1]
		}
		if f[9] == 0 && f[3] > limit {
			continue
		}
		selected = append(selected, i)
	}
	for i, index := range selected {
		f := defs.Techs[index].Fields
		if i+1 < len(selected) && f[9] == 0 {
			if f[3] != limit {
				if owner != nil {
					for _, id := range f[10:12] {
						if uint32(id) < 2048 {
							owner.Recipes[id>>5] |= 1 << (id & 31)
						}
					}
				}
				continue
			}
			limit = -2
		} else if i+1 == len(selected) && limit == -2 {
			continue
		}
		s.Techs = append(s.Techs, f[0])
	}
}

func (s Skill) DisplayTechs(defs *resource.Skills, job int32, capacity int) []int32 {
	if capacity < 1 {
		return nil
	}
	s.Techs = nil
	s.techs(defs, defs.Limit(s.ID, job), capacity, nil)
	return s.Techs
}
func (l *Login) RidingLevel() int32 {
	if len(l.Items) <= 7 {
		return -1
	}
	i := l.Items[7]
	if i == nil || i.Fields[3] != 22 || !i.Enabled {
		return -1
	}
	id := i.Fields[0]
	if id < 0x24b9 || id >= 0x24e1+40 {
		return -1
	}
	level := (id-1)%10 + 1
	if id >= 0x24e1 {
		level += 10
	}
	return level
}
