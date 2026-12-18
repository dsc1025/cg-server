package messages

import (
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"os"
	"testing"
)

func TestCatalog(t *testing.T) {
	t.Chdir(t.TempDir())
	base := Load("missing")
	digest := sha256.New()
	for data := defaults; len(data) > 0; {
		id := int32(binary.LittleEndian.Uint16(data))
		n := int(binary.LittleEndian.Uint16(data[2:]))
		data = data[4+n:]
		text, ok := base[id]
		if !ok {
			t.Fatalf("missing default %d", id)
		}
		digest.Write([]byte(text))
		digest.Write([]byte{0})
	}
	if len(base) != 3136 || fmt.Sprintf("%x", digest.Sum(nil)) != "ac228ccbda7092628ef1c1b04017e9f36d17909519f3a3946aa038a15b53362b" {
		t.Fatalf("CP950 mismatch: %d %x", len(base), digest.Sum(nil))
	}
	for data, want := range map[string]string{"3: 你好": "你好", "3: \xc4\xe3\xba\xc3": base[3], "3: [": base[3], "3: new\n9000: bad\n4: later": "new"} {
		if e := os.WriteFile("msg.yml", []byte(data), 0600); e != nil {
			t.Fatal(e)
		}
		got := Load("msg.yml")
		if got[3] != want || got[4] != base[4] {
			t.Fatal(got[3], got[4])
		}
	}
	if err := Export("export"); err != nil {
		t.Fatal(err)
	}
	b, e := os.ReadFile("export")
	if e != nil || fmt.Sprintf("%x", sha256.Sum256(b)) != "382e5c392531dd8538d9e3857a8f00f4ebbc46721deebdf58c334358e4c11ab9" {
		t.Fatal("UTF-8 export mismatch")
	}
}
