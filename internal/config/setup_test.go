package config

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestSetup(t *testing.T) {
	path := filepath.Join(t.TempDir(), "配置.cf")
	if err := os.WriteFile(path, []byte("DEBUGLEVEL=258\nacservport=-1\ndbquenum=OFF\nacserv="+strings.Repeat("a", 60)+"\ntopdir=资料\nitemfile=原名\nITEMFILE=子\\Item.txt=ignored"), 0600); err != nil {
		t.Fatal(err)
	}
	s, e := LoadSetup(path, "node.domain", 1)
	if e != nil || s.Numbers["debuglevel"] != 2 || s.Numbers["acservport"] != 65535 || s.Numbers["dbquenum"] != 1 || len(s.Text["acserv"]) != 31 || s.Resource("itemfile") != filepath.Join("资料", "子", "Item.txt") {
		t.Fatal(s, e)
	}
	if err := os.WriteFile(path+".node", []byte("debuglevel=1"), 0600); err != nil {
		t.Fatal(err)
	}
	s, e = LoadSetup(path, "node.domain", 3)
	if e != nil || s.Path != path+".node" || s.Numbers["debuglevel"] != 3 || len(s.Text) != 0 {
		t.Fatal(s, e)
	}
}

func TestUTF8Capacity(t *testing.T) {
	if limited("甲乙", 6) != "甲" || limited("甲乙", 7) != "甲乙" || limited("😀", 4) != "" {
		t.Fatal("invalid UTF-8 boundary")
	}
}
