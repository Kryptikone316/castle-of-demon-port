/* The languages the port offers: those TreeFrogUI has a pack for, less Arabic,
 * which needs right-to-left and joined letters that the text here cannot do.
 * In ZG_... order (engine.h). All but English and Japanese are drafts that no
 * native speaker has looked over yet.
 *
 * `code` is TreeFrogUI's name for the language; a translation of the game's
 * messages is looked for as <lang_dir>/<scene folder>.<file>.txt. Japanese is
 * the game's own text. Only the port's own words are here: the game's title and
 * pause menus are pictures, and stay as they are.
 *
 * tools/bakefont.py takes the characters for the font from this file; those
 * between the "Chinese forms" marks are baked again in their Chinese shapes. */
#ifndef LANGUAGES_H
#define LANGUAGES_H

#include <stddef.h>

enum {
	W_OPTIONS, W_LANGUAGE, W_MUSIC, W_BACK, W_HELP_OPTIONS,
	W_USER_STAGE, W_DEMO, W_REIMAGINED, W_MIRRORED,
	W_CONTINUE_REIMAGINED, W_CONTINUE_MIRRORED, W_HELP_CHOOSER,
	W_COUNT
};

typedef struct {
	const char *code;       /* as written in system.ini */
	const char *file;       /* NULL: the game's own Japanese */
	const char *name;       /* what the language calls itself */
	const char *words[W_COUNT];
} ZgLanguage;

static const ZgLanguage zg_languages[ZG_LANGUAGES] = {
	[ZG_ENGLISH] = { "en_US", "en", "English", {
		"Options", "Language", "Music", "Back", "Left/Right change    B OK    A back",
		"User Stage", "Demo Stage", "Stage 1 Reimagined", "Stage 1 Mirrored",
		"Continue Reimagined", "Continue Mirrored", "B OK    A back" } },
	[ZG_JAPANESE] = { "ja_JP", NULL, "日本語", {
		"オプション", "言語", "音楽", "戻る", "←→ 変更   B 決定   A 戻る",
		"ユーザーステージ", "デモステージ", "ステージ1 再構築版", "ステージ1 左右反転版",
		"再構築版のつづきから", "反転版のつづきから", "B 決定   A 戻る" } },
	[ZG_GERMAN] = { "de_DE", "de", "Deutsch", {
		"Optionen", "Sprache", "Musik", "Zurück", "Links/Rechts: ändern    B: OK    A: zurück",
		"Eigene Level", "Demo-Level", "Level 1: neu erdacht", "Level 1: gespiegelt",
		"Weiter: neu erdacht", "Weiter: gespiegelt", "B: OK    A: zurück" } },
	[ZG_SPANISH] = { "es_ES", "es", "Español", {
		"Opciones", "Idioma", "Música", "Volver", "Izq./Der.: cambiar    B: aceptar    A: volver",
		"Fases de usuario", "Fase de demostración", "Fase 1 reimaginada", "Fase 1 en espejo",
		"Continuar: reimaginada", "Continuar: en espejo", "B: aceptar    A: volver" } },
	[ZG_FRENCH] = { "fr_FR", "fr", "Français", {
		"Options", "Langue", "Musique", "Retour", "Gauche/Droite : changer    B : OK    A : retour",
		"Niveaux utilisateur", "Niveau de démo", "Niveau 1 réinventé", "Niveau 1 en miroir",
		"Continuer : réinventé", "Continuer : miroir", "B : OK    A : retour" } },
	[ZG_ITALIAN] = { "it_IT", "it", "Italiano", {
		"Opzioni", "Lingua", "Musica", "Indietro", "Sinistra/Destra: cambia    B: OK    A: indietro",
		"Livelli utente", "Livello dimostrativo", "Livello 1 reinventato", "Livello 1 a specchio",
		"Continua: reinventato", "Continua: a specchio", "B: OK    A: indietro" } },
	[ZG_POLISH] = { "pl_PL", "pl", "Polski", {
		"Opcje", "Język", "Muzyka", "Wstecz", "Lewo/Prawo: zmiana    B: OK    A: wstecz",
		"Etapy użytkownika", "Etap pokazowy", "Etap 1 na nowo", "Etap 1 w lustrze",
		"Kontynuuj: na nowo", "Kontynuuj: lustro", "B: OK    A: wstecz" } },
	[ZG_PORTUGUESE] = { "pt_BR", "pt_BR", "Português (BR)", {
		"Opções", "Idioma", "Música", "Voltar", "Esquerda/Direita: mudar    B: OK    A: voltar",
		"Fases do usuário", "Fase de demonstração", "Fase 1 reimaginada", "Fase 1 espelhada",
		"Continuar: reimaginada", "Continuar: espelhada", "B: OK    A: voltar" } },
	[ZG_RUSSIAN] = { "ru_RU", "ru", "Русский", {
		"Настройки", "Язык", "Музыка", "Назад", "Влево/Вправо: изменить    B: OK    A: назад",
		"Свои уровни", "Демо-уровень", "Уровень 1: по-новому", "Уровень 1: зеркальный",
		"Продолжить: по-новому", "Продолжить: зеркальный", "B: OK    A: назад" } },
	[ZG_TURKISH] = { "tr_TR", "tr", "Türkçe", {
		"Seçenekler", "Dil", "Müzik", "Geri", "Sol/Sağ: değiştir    B: Tamam    A: geri",
		"Kullanıcı Bölümü", "Deneme Bölümü", "Bölüm 1: Yeniden", "Bölüm 1: Aynalı",
		"Devam: Yeniden", "Devam: Aynalı", "B: Tamam    A: geri" } },
	/* Chinese forms */
	[ZG_CHINESE] = { "zh_CN", "zh_CN", "简体中文", {
		"选项", "语言", "音乐", "返回", "←→ 更改   B 确定   A 返回",
		"用户关卡", "试玩关卡", "第1关 重构版", "第1关 镜像版",
		"继续重构版", "继续镜像版", "B 确定   A 返回" } },
	/* end of Chinese forms */
};

#endif
