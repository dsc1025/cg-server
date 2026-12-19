package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
)

type Pet struct {
	Fields                    [73]int32
	Skills, Sequences         [10]int32
	Text                      [5]string
	Bonus                     [5]int32
	Flags                     uint32
	UUID                      string
	Capacity, Weight, Loyalty int32
	Equipment                 [5]*Item
	Status, BeforeInjury      Status
}

func (pet *Pet) loyalty(owner *Login, d *resource.Skills, p config.Primary) int32 {
	f := pet.Fields
	divisor := f[50]
	if divisor < 1 {
		divisor = 100
	}
	ratio := float32(owner.State.Level*owner.Status.Modifiers[2]) / float32(divisor*f[8])
	base := min(int32(100), trunc(float64(ratio*100)))
	base = min(100, max(0, base+min(100, max(-100, trunc(float64(f[51])*.01)))))
	limit := min(100, p.Integer("defaultloyalty", 60))
	override := p.Integer("maxloyalty", 100)
	if override < 0 || override > 100 {
		override = 100
	}
	for _, skill := range owner.Skills {
		if skill.ID != 71 {
			continue
		}
		jobLimit := d.Limit(71, owner.State.MainJob)
		for j := len(skill.Techs) - 1; j >= 0; j-- {
			i, ok := d.TechIndex[skill.Techs[j]]
			if !ok {
				continue
			}
			tech := d.Techs[i].Fields
			grade := tech[3]
			if tech[2] != 71 || grade > jobLimit || (grade-1)*10 > owner.Status.LevelLimit {
				continue
			}
			if n := p.Integer("usepettrainmax", 0); n > 0 && n <= grade {
				return override
			}
			rate := p.Integer("trainrate", 10)
			n := grade * rate * 100 / max(1, f[8])
			if idx, ok := d.SkillIndex[71]; ok {
				job := d.Skills[idx].Fields[16]
				if job == owner.State.JobAncestry || job == owner.State.MainJob {
					multiplier := float64(1)
					if raw := p["trainjobrate"]; raw != "" {
						multiplier, _ = strconv.ParseFloat(raw, 32)
					}
					n = trunc(float64(float32(grade) * float32(multiplier) * float32(rate) * 100 / float32(max(1, f[8]))))
				}
			}
			return min(base, max(limit, n))
		}
		return min(base, limit)
	}
	switch limit {
	case -1:
		return 0
	case -3:
		return override
	}
	return min(base, limit)
}
func (l *Login) BankPetStatus(slot int, d *resource.Data, cfg config.Primary) error {
	pet := l.BankPets[slot]
	if pet == nil {
		return nil
	}
	r, err := ReadStatRules(cfg)
	if err != nil {
		return err
	}
	view := *pet
	for i, item := range view.Equipment {
		if item != nil {
			copyItem := *item
			view.Equipment[i] = &copyItem
		}
	}
	if err := view.restore(l, d, r, cfg); err != nil {
		return err
	}
	pet.Status, pet.Loyalty, pet.Weight = view.Status, view.Loyalty, view.Weight
	return nil
}

func (l *Login) RecalculatePet(slot int, d *resource.Data, cfg config.Primary) error {
	pet := l.Pets[slot]
	if pet == nil || d == nil || d.Skills == nil || d.Crafting == nil {
		return ErrStatus
	}
	r, err := ReadStatRules(cfg)
	if err != nil {
		return err
	}
	return pet.restore(l, d, r, cfg)
}

func (pet *Pet) restore(owner *Login, d *resource.Data, r StatRules, p config.Primary) error {
	f := &pet.Fields
	if f[0] != 3 {
		return ErrStatus
	}
	pet.Loyalty = pet.loyalty(owner, d.Skills, p)
	var total int32
	v := Status{Modifiers: [18]int32{f[16], 0, 0, f[28], f[29], f[30], f[31], f[22], f[23], f[24], f[25], f[26], f[27]}}
	copy(v.Elements[:], f[18:22])
	for i, n := range f[11:16] {
		total += n
		v.Attributes[i] = n * 10 / 10
	}
	v.Values = r.Pet.base(v.Attributes)
	v.BaseRecovery = v.Values[6]
	if pet.Capacity < 1 {
		pet.Capacity = 2000
		if f[8] > 1 {
			pet.Capacity += total/100 + f[8]*8
		}
	}
	pet.Weight = 0
	for _, item := range pet.Equipment {
		if item != nil {
			pet.Weight += item.Fields[78]
		}
	}
	applied := false
	for _, item := range pet.Equipment {
		if item == nil {
			continue
		}
		item.Enabled = pet.Weight <= pet.Capacity
		if !item.Enabled {
			continue
		}
		applied = true
		percent := item.Fields[17] != 0
		for i, k := range baseFields {
			v.Values[i] = increment(v.Values[i], item.Fields[k], percent)
		}
		for i, k := range modifierFields[:13] {
			if i == 1 || i == 2 {
				continue
			}
			v.Modifiers[i] = increment(v.Modifiers[i], item.Fields[k], percent)
		}
		v.elements(item.Fields[:], 32, percent)
	}
	if applied {
		f[16] = max(1, min(r.Max[0], f[16]))
		for i := 3; i < 13; i++ {
			v.Modifiers[i] = max(-100, min(v.Modifiers[i], r.Max[i]))
		}
		for i, n := range v.Elements {
			v.Elements[i] = max(0, min(100, n))
		}
	}
	if err := v.suits(pet.Equipment[:], d.Crafting.Suits, r, &f[16], true); err != nil {
		return err
	}
	pet.BeforeInjury = v
	v.Values[6] = max(0, v.Values[6])
	v.injury(f[38])
	f[9] = min(f[9], v.Values[0])
	f[10] = min(f[10], v.Values[1])
	pet.Status = v
	return nil
}
