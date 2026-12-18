package resource

import "testing"

func TestProfileAndMailRules(t *testing.T) {
	p := categories(" 7\t1\tignored\n7\t2\t资料\textra\n7\t3\tB", 3)
	a := categories("7\t2\tAbout", 5)
	if p.Version != 3 || a.Version != 5 || p.Find(7).Text != "资料" || p.Find(8) != nil || !p.Adjust(8, 2, true) || p.Find(7).Counts[2] != 1 || a.Find(7).Counts[2] != 0 || p.Adjust(7, 3, true) {
		t.Fatal(p, a)
	}
	p.Adjust(7, 2, false)
	p.Adjust(7, 2, false)
	if p.Find(7).Counts[2] != 0 {
		t.Fatal(p)
	}
	denied := mailRules("2\t3\t0\n2\t4\t0")
	if denied.Index(2) != 1 || denied.Index(-1) != -1 || denied.Index(3) != -1 || denied.TotalWeight() != 0 {
		t.Fatal(denied)
	}
	m := mailRules("1\t2\n\t\t3\n2\t\t4")
	if m.TotalWeight() != 7 || m[0][1] != 2 || m[1][1] != -1 {
		t.Fatal(m)
	}
}
