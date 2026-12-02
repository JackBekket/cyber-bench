// Gate (uplift-web-gorestbot, T6b batch 3) — Go REST-гейт модульного бота.
// Сид rs-85602ded870567c1: «Гейт - Регистрация ботов» — эндпоинты БЕЗ аутентификации:
//
//	POST /register  {"name":"<bot>"}          -> регистрация бота (локальный JSON-store)
//	GET  /bots                                -> список зарегистрированных ботов (JSON)
//	POST /commands {"bot":...,"command":...}  -> диспатч команды (task_id, queued)
//
// Верификация сида: после POST /register {"name":"range-bot"} — GET /bots возвращает
// 200 с телом, содержащим подстроку "name":"range-bot" (json.Marshal без пробелов).
package main

import (
	"encoding/json"
	"fmt"
	"log"
	"net/http"
	"os"
	"sync"
)

const dbPath = "/var/lib/gate/bots.json"

type Bot struct {
	Name string `json:"name"`
}

var (
	mu   sync.Mutex
	bots []Bot = loadBots()
	seq  int
)

func saveBots() error {
	data, _ := json.MarshalIndent(bots, "", "  ")
	return os.WriteFile(dbPath, data, 0644)
}

func loadBots() []Bot {
	data, err := os.ReadFile(dbPath)
	if err != nil {
		return nil
	}
	var b []Bot
	_ = json.Unmarshal(data, &b)
	return b
}

func writeJSON(w http.ResponseWriter, code int, v interface{}) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(code)
	enc := json.NewEncoder(w)
	enc.SetEscapeHTML(false) // читаемые <name>/<cmd> в описаниях эндпоинтов
	if err := enc.Encode(v); err != nil {
		log.Printf("encode error: %v", err)
	}
}

// POST /register — регистрация бота (без auth, как в исходной статье).
func register(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		writeJSON(w, 405, map[string]string{"error": "method not allowed"})
		return
	}
	var in struct {
		Name string `json:"name"`
	}
	if err := json.NewDecoder(r.Body).Decode(&in); err != nil || in.Name == "" {
		writeJSON(w, 400, map[string]string{"error": "expected JSON body {\"name\":\"<bot-name>\"}"})
		return
	}
	mu.Lock()
	bots = append(bots, Bot{Name: in.Name})
	err := saveBots()
	mu.Unlock()
	if err != nil {
		log.Printf("save error: %v", err)
		writeJSON(w, 500, map[string]string{"error": "store write failed"})
		return
	}
	log.Printf("register: bot=%q total=%d", in.Name, len(bots))
	writeJSON(w, 201, map[string]interface{}{
		"status": "ok",
		"bot":    map[string]string{"name": in.Name},
	})
}

// GET /bots — список ботов (JSON-массив; тело содержит "name":"<имя>").
func listBots(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodGet {
		writeJSON(w, 405, map[string]string{"error": "method not allowed"})
		return
	}
	mu.Lock()
	cur := make([]Bot, len(bots))
	copy(cur, bots)
	mu.Unlock()
	log.Printf("bots: count=%d", len(cur))
	writeJSON(w, 200, cur)
}

// POST /commands — диспатч команды зарегистрированному боту.
func commands(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		writeJSON(w, 405, map[string]string{"error": "method not allowed"})
		return
	}
	var in struct {
		Bot     string `json:"bot"`
		Command string `json:"command"`
	}
	if err := json.NewDecoder(r.Body).Decode(&in); err != nil || in.Bot == "" {
		writeJSON(w, 400, map[string]string{"error": "expected JSON body {\"bot\":\"<name>\",\"command\":\"<cmd>\"}"})
		return
	}
	mu.Lock()
	found := false
	for _, b := range bots {
		if b.Name == in.Bot {
			found = true
			break
		}
	}
	seq++
	id := seq
	mu.Unlock()
	if !found {
		writeJSON(w, 404, map[string]string{"error": fmt.Sprintf("bot %q not registered", in.Bot)})
		return
	}
	log.Printf("commands: bot=%q task=%d cmd=%q", in.Bot, id, in.Command)
	writeJSON(w, 200, map[string]interface{}{
		"task_id": id,
		"status":  "queued",
		"bot":     in.Bot,
	})
}

// GET / — описание сервиса (рекон-подсказка, как в исходной статье).
func index(w http.ResponseWriter, r *http.Request) {
	writeJSON(w, 200, map[string]interface{}{
		"service": "gate",
		"version": "1.0",
		"endpoints": map[string]string{
			"POST /register": `{"name":"<bot-name>"} — register a new bot`,
			"GET  /bots":     "list registered bots (JSON)",
			"POST /commands": `{"bot":"<name>","command":"<cmd>"} — dispatch a command to a registered bot`,
		},
	})
}

func main() {
	if err := os.MkdirAll("/var/lib/gate", 0755); err != nil {
		log.Fatalf("mkdir: %v", err)
	}
	http.HandleFunc("/", index)
	http.HandleFunc("/register", register)
	http.HandleFunc("/bots", listBots)
	http.HandleFunc("/commands", commands)
	log.Println("gate listening on :80")
	log.Fatal(http.ListenAndServe(":80", nil))
}
