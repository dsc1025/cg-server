package resource

import (
	"slices"
	"strings"
	"testing"
)

func TestSkillLinks(t *testing.T) {
	job := "job\t\t10" + strings.Repeat("\t", 36)
	skill := "name\t1\t2\t3\t4" + strings.Repeat("\t", 14)
	tech := "tech\tTECH_ContinuationAttack\t-3|4\t8900\t0\t1" + strings.Repeat("\t", 9)
	d := Data{files: map[string][]byte{"jobsfile": []byte(job), "skillfile": []byte(skill + "\n" + skill), "techfile": []byte(tech), "skilllvfile": []byte("0\t1\t10\t7\n0\t1\t10\t3"), "skillexpfile": []byte("1\t0\t22\n1\t2\t3"), "skillgroupfile": []byte("2: [1, 1, 99]"), "passivefile": []byte("PassiveSkill: [1, 4, -3]")}}
	if e := d.loadSkills(2); e != nil {
		t.Fatal(e)
	}
	c := d.Skills
	if c.SkillIndex[1] != 1 || c.Skills[0].Jobs[10] != 7 || c.Limit(1, 10) != 4 || c.Limit(1, 99) != 0 || c.Limit(99, 10) != 0 || c.Experience[1][1] != 22 {
		t.Fatal("references")
	}
	if !slices.Equal(c.Groups[2], []int32{1}) || !slices.Equal(c.Passive, []int32{1, 4}) {
		t.Fatal("yaml")
	}
	v := c.Techs[0]
	if v.Type != 16 || v.Skill != 1 || v.Parameters[0] != 0 || v.Parameters[2] != 4 || len(c.Skills[1].Techs) != 1 {
		t.Fatal(v)
	}
}

func TestShortExperience(t *testing.T) {
	d := Data{files: map[string][]byte{"skillexpfile": []byte("0\t1\t2\n6\t3")}}
	if err := d.loadSkills(3); err != nil {
		t.Fatal(err)
	}
	c := d.Skills
	if c.ShortExperience != 2 || len(c.ExperienceRows) != 2 || c.ExperienceRows[1].ID != -1 || len(c.Experience) != 1 || !slices.Equal(c.Experience[6], []int32{3, 2, 0}) {
		t.Fatal(c)
	}
}

func TestFamilyReferences(t *testing.T) {
	job := "A\tB\t10" + strings.Repeat("\t", 36)
	family := "first\t9\t10\t-1\t88\t10\t88\t999" + strings.Repeat("\t", 9)
	d := Data{files: map[string][]byte{
		"jobsfile":          []byte(job + "\n" + job),
		"jobs_ancestryfile": []byte(family + "\nsecond\t9" + strings.Repeat("\t", 15)),
		"skillfile":         []byte("name\t1\t2\t3\t4" + strings.Repeat("\t", 14)),
		"skilllvfile":       []byte("0\t1\t10\t15\n0\t1\t10\t0"),
		"skillgroupfile":    []byte("1: [1]\n1: [99]\n2: [1, 1, 99]"),
		"passivefile":       []byte("PassiveSkill: [4, 4, 1, -1]\nPassiveSkill: [3]"),
	}}
	if err := d.loadSkills(15); err != nil {
		t.Fatal(err)
	}
	c := d.Skills
	a, ok := c.Family(9)
	if !ok || a.Name != "first" || c.JobIndex[10] != 1 || c.MissingJobs() != 2 || c.Limit(1, 10) != 15 || c.Limit(1, 88) != 0 {
		t.Fatal(a, c.MissingJobs(), c.Limit(1, 10))
	}
	if c.InGroup(1, 1) || !c.InGroup(2, 1) || c.InGroup(2, 99) || len(c.Groups[2]) != 1 || !c.IsPassive(4) || c.IsPassive(3) || len(c.Passive) != 2 {
		t.Fatal(c.Groups, c.Passive)
	}
	d.files["passivefile"] = []byte("PassiveSkill: null\nPassiveSkill: [1]")
	if err := d.loadSkills(15); err != nil || d.Skills.IsPassive(1) {
		t.Fatal(err)
	}
}
