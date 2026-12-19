#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_camera_ptr.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_text_generator.h"
#include "bn_colors.h"
#include "bn_math.h"
#include "bn_sram.h"
#include "bn_string.h"
#include "bn_vector.h"
#include "bn_random.h"
#include "bn_music.h"
#include "bn_music_items.h"
#include "bn_sound_item.h"
#include "bn_sound_items.h"

#include "common_variable_8x8_sprite_font.h"
#include "bn_regular_bg_items_bg_deck.h"
#include "bn_regular_bg_items_bg_docks.h"
#include "bn_regular_bg_items_bg_lab.h"
#include "bn_regular_bg_items_bg_command.h"
#include "bn_regular_bg_items_bg_menu.h"

#include "bn_sprite_items_spr_sonny.h"
#include "bn_sprite_items_spr_louis.h"
#include "bn_sprite_items_spr_veradux.h"
#include "bn_sprite_items_spr_zpci.h"
#include "bn_sprite_items_spr_mutant.h"
#include "bn_sprite_items_spr_boss_warden.h"
#include "bn_sprite_items_spr_boss_abom.h"
#include "bn_sprite_items_spr_boss_commander.h"
#include "bn_sprite_items_spr_boss_bounty.h"
#include "bn_sprite_items_spr_cursor.h"
#include "bn_sprite_items_spr_bar_hp.h"
#include "bn_sprite_items_spr_bar_foc.h"
#include "bn_sprite_items_spr_status_icons.h"

#include "game_types.h"

using namespace sonny;

namespace
{
    void play_sfx(const SaveData& save, const bn::sound_item& sfx)
    {
        if(save.sfx_enabled) sfx.play();
    }

    bn::regular_bg_ptr create_zone_bg(int zone, bn::camera_ptr& cam)
    {
        int z = zone % 4;
        bn::regular_bg_ptr bg = (z == 0) ? bn::regular_bg_items::bg_deck.create_bg(8, 48) :
                                (z == 1) ? bn::regular_bg_items::bg_docks.create_bg(8, 48) :
                                (z == 2) ? bn::regular_bg_items::bg_lab.create_bg(8, 48) :
                                           bn::regular_bg_items::bg_command.create_bg(8, 48);
        bg.set_camera(cam);
        return bg;
    }

    bn::sprite_ptr create_party_sprite(int member_idx, bn::fixed x, bn::fixed y)
    {
        if(member_idx == 0) return bn::sprite_items::spr_sonny.create_sprite(x, y);
        if(member_idx == 1) return bn::sprite_items::spr_louis.create_sprite(x, y);
        return bn::sprite_items::spr_veradux.create_sprite(x, y);
    }

    const Skill* get_member_skills(const SaveData& save, int member_idx)
    {
        if(member_idx == 0) return CLASS_SKILLS[static_cast<int>(save.player_class)];
        if(member_idx == 1) return LOUIS_SKILLS;
        return VERADUX_SKILLS;
    }

    Battler build_party_member(const SaveData& save, int idx)
    {
        int w_idx = save.equipped_weapon[idx];
        int a_idx = save.equipped_armor[idx];
        int b_atk = (w_idx >= 0 ? SHOP_ITEMS[w_idx].atk_bonus : 0) + (a_idx >= 0 ? SHOP_ITEMS[a_idx].atk_bonus : 0);
        int b_def = (w_idx >= 0 ? SHOP_ITEMS[w_idx].def_bonus : 0) + (a_idx >= 0 ? SHOP_ITEMS[a_idx].def_bonus : 0);
        int b_hp  = (w_idx >= 0 ? SHOP_ITEMS[w_idx].hp_bonus  : 0) + (a_idx >= 0 ? SHOP_ITEMS[a_idx].hp_bonus  : 0);

        int base_hp  = (idx == 0 ? 115 : (idx == 1 ? 100 : 95)) + save.level * 18 + b_hp;
        int base_atk = (idx == 0 ? 18  : (idx == 1 ? 16  : 14)) + save.level * (idx == 0 ? 4 : 3) + b_atk;
        int base_def = (idx == 0 ? 10  : (idx == 1 ? 12  : 10)) + save.level * (idx == 0 ? 2 : 1) + b_def;

        return Battler{PARTY_NAMES[idx], base_hp, base_hp, 100, 100, base_atk, base_def};
    }

    int bar_frame(int val, int max_val)
    {
        if(val <= 0 || max_val <= 0) return 0;
        int f = (val * 8 + max_val - 1) / max_val;
        return bn::clamp(f, 1, 8);
    }

    void run_hit_vfx(const SaveData& save, bn::camera_ptr& cam, bn::sprite_ptr& attacker,
                     bn::sprite_ptr& target, bn::fixed lunge_x, bool heavy)
    {
        bn::sprite_palette_ptr pal = target.palette();
        for(int i = 0; i < 6; ++i) { attacker.set_x(attacker.x() + lunge_x); bn::core::update(); }

        play_sfx(save, heavy ? bn::sound_items::sfx_heavy : bn::sound_items::sfx_hit);

        pal.set_fade(bn::colors::white, 1);
        int frames = heavy ? 10 : 5;
        for(int i = 0; i < frames; ++i)
        {
            if(save.shake_enabled)
                cam.set_position((i % 2 == 0) ? 3 : -3, (i % 3 == 0) ? 2 : -2);
            bn::core::update();
        }
        cam.set_position(0, 0);
        pal.set_fade(bn::colors::white, 0);

        for(int i = 0; i < 6; ++i) { attacker.set_x(attacker.x() - lunge_x); bn::core::update(); }
    }

    int calc_damage(const Battler& atk, const Battler& def, int power, bn::random& rng)
    {
        int raw = (atk.atk * power) / 100;
        int mitigated = raw - (def.def / 2);
        if(def.shield_turns > 0) mitigated /= 2;
        return bn::max(4, mitigated + rng.get_int(5) - 2);
    }

    void tick_status(Battler& b)
    {
        if(b.poison_turns > 0 && b.alive())
        {
            b.hp = bn::max(1, b.hp - (b.max_hp / 10));
            b.poison_turns--;
        }
        if(b.shield_turns > 0) b.shield_turns--;
        for(int& cd : b.cooldowns) if(cd > 0) cd--;
    }

    int first_alive(const bn::vector<Battler, 3>& list)
    {
        for(int i = 0; i < list.size(); ++i)
            if(list[i].alive()) return i;
        return -1;
    }

    int count_alive(const bn::vector<Battler, 3>& list)
    {
        int n = 0;
        for(const auto& b : list) if(b.alive()) n++;
        return n;
    }

    int lowest_hp_ally(const bn::vector<Battler, 3>& party)
    {
        int best = -1;
        for(int i = 0; i < party.size(); ++i)
        {
            if(!party[i].alive()) continue;
            if(best < 0 || (party[i].hp * 100 / party[i].max_hp) < (party[best].hp * 100 / party[best].max_hp))
                best = i;
        }
        return best;
    }

    bool is_offensive(EffectType eff)
    {
        return eff == EffectType::DAMAGE || eff == EffectType::POISON || eff == EffectType::STUN;
    }

    void animate_idle(bn::vector<bn::sprite_ptr, 3>& party_sprs, const int p_base_y[3],
                      bn::vector<bn::sprite_ptr, 3>& enemy_sprs, const int e_base_y[3], int& tick)
    {
        tick++;
        for(int i = 0; i < party_sprs.size(); ++i)
        {
            bn::fixed bob = bn::degrees_sin(((tick * 4) + i * 90) % 360) * 1;
            party_sprs[i].set_y(p_base_y[i] + bob);
        }
        for(int i = 0; i < enemy_sprs.size(); ++i)
        {
            bn::fixed bob = bn::degrees_sin(((tick * 4) + 45 + i * 110) % 360) * 1;
            enemy_sprs[i].set_y(e_base_y[i] + bob);
        }
    }

    void update_bars_and_icons(const bn::vector<Battler, 3>& party, const bn::vector<bn::sprite_ptr, 3>& p_sprs,
                               const bn::vector<Battler, 3>& enemies, const bn::vector<bn::sprite_ptr, 3>& e_sprs,
                               bn::vector<bn::sprite_ptr, 18>& hud_sprs, bn::camera_ptr& cam)
    {
        hud_sprs.clear();

        auto attach_unit_ui = [&](const Battler& b, const bn::sprite_ptr& spr, int y_off)
        {
            if(!b.alive()) return;
            bn::sprite_ptr hp_b = bn::sprite_items::spr_bar_hp.create_sprite(
                spr.x(), spr.y() + y_off, bar_frame(b.hp, b.max_hp));
            hp_b.set_camera(cam);
            hud_sprs.push_back(bn::move(hp_b));

            int icon_frame = -1;
            if(b.stun_turns > 0)        icon_frame = 1;
            else if(b.poison_turns > 0) icon_frame = 0;
            else if(b.phase2)           icon_frame = 3;
            else if(b.shield_turns > 0) icon_frame = 2;

            if(icon_frame >= 0 && hud_sprs.size() < 18)
            {
                bn::sprite_ptr ic = bn::sprite_items::spr_status_icons.create_sprite(
                    spr.x() + 18, spr.y() - 22, icon_frame);
                ic.set_camera(cam);
                hud_sprs.push_back(bn::move(ic));
            }
        };

        for(int i = 0; i < party.size(); ++i)   attach_unit_ui(party[i], p_sprs[i], 28);
        for(int i = 0; i < enemies.size(); ++i) attach_unit_ui(enemies[i], e_sprs[i], enemies[i].is_boss ? 31 : 28);
    }

    void execute_skill(const SaveData& save, const Skill& sk, int rank, Battler& actor,
                       bn::vector<Battler, 3>& party, Battler& enemy, bn::camera_ptr& cam,
                       bn::sprite_ptr& spr_actor, bn::sprite_ptr& spr_enemy, bn::random& rng,
                       bn::string<32>& status_msg)
    {
        int scaled_power = sk.power + (rank - 1) * 15;
        actor.focus = bn::clamp(actor.focus - sk.focus_cost, 0, actor.max_focus);

        if(sk.effect == EffectType::HEAL)
        {
            int idx = lowest_hp_ally(party);
            if(idx >= 0)
            {
                party[idx].hp = bn::min(party[idx].max_hp, party[idx].hp + scaled_power);
                play_sfx(save, bn::sound_items::sfx_heal);
                status_msg = actor.name;
                status_msg.append(" HEALED ");
                status_msg.append(party[idx].name);
            }
        }
        else if(sk.effect == EffectType::MASS_HEAL)
        {
            for(auto& p : party)
                if(p.alive()) p.hp = bn::min(p.max_hp, p.hp + scaled_power);
            play_sfx(save, bn::sound_items::sfx_heal);
            status_msg = "VERADUX MASS MEND!";
        }
        else if(sk.effect == EffectType::PURIFY)
        {
            for(auto& p : party) { p.poison_turns = 0; p.stun_turns = 0; }
            int idx = lowest_hp_ally(party);
            if(idx >= 0) party[idx].shield_turns = 2;
            play_sfx(save, bn::sound_items::sfx_heal);
            status_msg = "SQUAD PURIFIED + SHIELD!";
        }
        else if(sk.effect == EffectType::SHIELD)
        {
            actor.shield_turns = 2;
            play_sfx(save, bn::sound_items::sfx_heal);
            status_msg = "AEGIS SHIELD ACTIVE!";
        }
        else if(sk.effect == EffectType::FOCUS_STIM)
        {
            party[0].focus = bn::min(party[0].max_focus, party[0].focus + scaled_power);
            play_sfx(save, bn::sound_items::sfx_heal);
            status_msg = "LOUIS BOOSTED SONNY!";
        }
        else
        {
            int dmg = calc_damage(actor, enemy, scaled_power, rng);
            enemy.hp = bn::max(0, enemy.hp - dmg);
            if(sk.effect == EffectType::POISON) enemy.poison_turns = 3;
            if(sk.effect == EffectType::STUN)   enemy.stun_turns = 1;
            run_hit_vfx(save, cam, spr_actor, spr_enemy, 4, scaled_power >= 120);
            if(!enemy.alive()) spr_enemy.set_visible(false);

            status_msg = actor.name;
            status_msg.append(" HIT ");
            status_msg.append(enemy.name);
            status_msg.append(" -");
            status_msg.append(bn::to_string<4>(dmg));

            if(enemy.is_boss && !enemy.phase2 && enemy.alive() && enemy.hp <= enemy.max_hp / 2)
            {
                enemy.phase2 = true;
                enemy.atk += 10;
                play_sfx(save, bn::sound_items::sfx_heavy);
                if(save.shake_enabled)
                {
                    for(int i = 0; i < 10; ++i)
                    {
                        cam.set_position((i % 2 == 0) ? 4 : -4, 0);
                        bn::core::update();
                    }
                    cam.set_position(0, 0);
                }
                status_msg = "BOSS ENRAGED! PHASE 2!";
            }
        }
    }

    bool execute_consumable(int item_idx, SaveData& save, Battler& actor,
                            bn::vector<Battler, 3>& party, bn::vector<bn::sprite_ptr, 3>& party_sprs,
                            bn::string<32>& status_msg)
    {
        if(save.consumables[item_idx] == 0) return false;

        if(item_idx == 0) // Medkit
        {
            int idx = lowest_hp_ally(party);
            if(idx < 0) return false;
            party[idx].hp = bn::min(party[idx].max_hp, party[idx].hp + CONSUMABLES[0].power);
            status_msg = "MEDKIT ON ";
            status_msg.append(party[idx].name);
        }
        else if(item_idx == 1) // Focus Stim
        {
            actor.focus = bn::min(actor.max_focus, actor.focus + CONSUMABLES[1].power);
            status_msg = actor.name;
            status_msg.append(" +50 FOCUS!");
        }
        else if(item_idx == 2) // Antidote
        {
            for(auto& p : party)
            {
                if(p.alive()) { p.poison_turns = 0; p.stun_turns = 0; p.shield_turns = 2; }
            }
            status_msg = "SQUAD CURED + SHIELD!";
        }
        else if(item_idx == 3) // Nano-Revive
        {
            int dead_idx = -1;
            for(int i = 0; i < party.size(); ++i)
                if(!party[i].alive()) { dead_idx = i; break; }
            if(dead_idx < 0)
            {
                status_msg = "NO FALLEN ALLIES!";
                return false;
            }
            party[dead_idx].hp = (party[dead_idx].max_hp * 60) / 100;
            party_sprs[dead_idx].set_visible(true);
            status_msg = "REVIVED ";
            status_msg.append(party[dead_idx].name);
        }

        save.consumables[item_idx]--;
        bn::sram::write(save);
        play_sfx(save, bn::sound_items::sfx_heal);
        return true;
    }

    // Split Bottom Command Box + Framed Top Status Bar
    void draw_battle_hud(bn::sprite_text_generator& text_gen, bn::vector<bn::sprite_ptr, 112>& ui_text,
                         const Battler& actor, bn::sprite_ptr& foc_bar,
                         const bn::string<32>& status_msg, const Skill skills[4],
                         bool item_mode, const SaveData& save)
    {
        ui_text.clear();

        // Top Framed Bar (y = -72 .. -60)
        text_gen.generate(-113, -71, status_msg, ui_text);
        text_gen.generate(46, -71, item_mode ? "[L/R:SKILL]" : "[L/R:ITEMS]", ui_text);

        // Left Bottom Box: Actor Name, HP, Focus Bar (x = -114 .. -36)
        bn::string<16> nm = actor.name;
        nm.append(" L");
        nm.append(bn::to_string<2>(save.level));
        text_gen.generate(-113, 41, nm, ui_text);

        bn::string<16> hp_str = "HP ";
        hp_str.append(bn::to_string<3>(actor.hp));
        hp_str.append("/");
        hp_str.append(bn::to_string<3>(actor.max_hp));
        text_gen.generate(-113, 53, hp_str, ui_text);

        text_gen.generate(-113, 66, "FOC", ui_text);
        foc_bar.set_position(-68, 66);
        foc_bar.set_tiles(bn::sprite_items::spr_bar_foc.tiles_item(), bar_frame(actor.focus, actor.max_focus));

        // Right Bottom Box: 2x2 Skills / Items Grid (x = -24 .. +114)
        for(int i = 0; i < 4; ++i)
        {
            int tx = (i % 2 == 0) ? -14 : 52;
            int ty = (i < 2) ? 45 : 63;
            if(!item_mode)
            {
                text_gen.generate(tx, ty, skills[i].name, ui_text);
            }
            else
            {
                bn::string<16> row = CONSUMABLES[i].name;
                row.append("x");
                row.append(bn::to_string<1>(save.consumables[i]));
                text_gen.generate(tx, ty, row, ui_text);
            }
        }
    }

    int select_target(const SaveData& save, const bn::vector<Battler, 3>& enemies,
                      const bn::vector<bn::sprite_ptr, 3>& enemy_sprs,
                      bn::vector<bn::sprite_ptr, 3>& party_sprs, const int p_base_y[3],
                      bn::vector<bn::sprite_ptr, 3>& e_sprs_anim, const int e_base_y[3], int& tick,
                      bn::sprite_ptr& cursor, bn::sprite_text_generator& text_gen,
                      bn::vector<bn::sprite_ptr, 112>& ui_text, const Battler& actor,
                      bn::sprite_ptr& foc_bar, const Skill skills[4])
    {
        int idx = first_alive(enemies);
        bn::string<32> prompt = "TARGET: ";
        while(true)
        {
            if(bn::keypad::up_pressed() || bn::keypad::left_pressed())
            {
                do { idx = (idx + enemies.size() - 1) % enemies.size(); } while(!enemies[idx].alive());
                play_sfx(save, bn::sound_items::sfx_move);
            }
            if(bn::keypad::down_pressed() || bn::keypad::right_pressed())
            {
                do { idx = (idx + 1) % enemies.size(); } while(!enemies[idx].alive());
                play_sfx(save, bn::sound_items::sfx_move);
            }
            if(bn::keypad::b_pressed()) { play_sfx(save, bn::sound_items::sfx_move); return -1; }
            if(bn::keypad::a_pressed()) { play_sfx(save, bn::sound_items::sfx_select); return idx; }

            animate_idle(party_sprs, p_base_y, e_sprs_anim, e_base_y, tick);
            cursor.set_position(enemy_sprs[idx].x() - 28, enemy_sprs[idx].y());
            prompt = "TARGET: ";
            prompt.append(enemies[idx].name);
            prompt.append(" (");
            prompt.append(bn::to_string<4>(enemies[idx].hp));
            prompt.append(")");
            draw_battle_hud(text_gen, ui_text, actor, foc_bar, prompt, skills, false, save);
            bn::core::update();
        }
    }

    void run_manual_turn(Battler& actor, bn::vector<Battler, 3>& party, bn::vector<bn::sprite_ptr, 3>& party_sprs,
                         const int p_base_y[3], bn::vector<Battler, 3>& enemies, const int e_base_y[3], int& tick,
                         const Skill skills[4], const uint8_t ranks[4],
                         SaveData& save, bn::camera_ptr& cam, bn::sprite_ptr& spr_actor,
                         bn::vector<bn::sprite_ptr, 3>& enemy_sprs, bn::sprite_ptr& cursor,
                         bn::sprite_ptr& foc_bar, bn::sprite_text_generator& text_gen,
                         bn::vector<bn::sprite_ptr, 112>& ui_text, bn::random& rng,
                         bn::string<32>& status_msg)
    {
        int sel = 0;
        bool item_mode = false;

        while(true)
        {
            if(bn::keypad::up_pressed() || bn::keypad::down_pressed())   { sel ^= 2; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::left_pressed() || bn::keypad::right_pressed()) { sel ^= 1; play_sfx(save, bn::sound_items::sfx_move); }

            if(bn::keypad::l_pressed() || bn::keypad::r_pressed())
            {
                item_mode = !item_mode;
                play_sfx(save, bn::sound_items::sfx_move);
                status_msg = item_mode ? "SELECT ITEM" : "SELECT SKILL";
            }

            if(bn::keypad::select_pressed())
            {
                save.manual_party = !save.manual_party;
                bn::sram::write(save);
                play_sfx(save, bn::sound_items::sfx_select);
                status_msg = save.manual_party ? "PARTY: MANUAL" : "PARTY: AUTO AI";
            }

            animate_idle(party_sprs, p_base_y, enemy_sprs, e_base_y, tick);
            cursor.set_position((sel % 2 == 0) ? -24 : 42, (sel < 2) ? 45 : 63);

            if(bn::keypad::a_pressed())
            {
                if(item_mode)
                {
                    if(execute_consumable(sel, save, actor, party, party_sprs, status_msg))
                        return;
                }
                else
                {
                    const Skill& sk = skills[sel];
                    if(actor.cooldowns[sel] == 0 && actor.focus >= sk.focus_cost)
                    {
                        int target_idx = first_alive(enemies);
                        if(is_offensive(sk.effect) && count_alive(enemies) > 1)
                        {
                            target_idx = select_target(save, enemies, enemy_sprs, party_sprs, p_base_y,
                                                       enemy_sprs, e_base_y, tick, cursor, text_gen, ui_text,
                                                       actor, foc_bar, skills);
                            if(target_idx < 0) continue;
                        }
                        actor.cooldowns[sel] = sk.cooldown_max;
                        execute_skill(save, sk, ranks[sel], actor, party, enemies[target_idx],
                                      cam, spr_actor, enemy_sprs[target_idx], rng, status_msg);
                        return;
                    }
                }
            }

            draw_battle_hud(text_gen, ui_text, actor, foc_bar, status_msg, skills, item_mode, save);
            bn::core::update();
        }
    }

    void show_result_screen(bool victory, int xp_gained, int gold_gained, int levels_gained,
                            bool first_bounty_bonus, const SaveData& save, bn::camera_ptr& cam,
                            bn::sprite_text_generator& text_gen, bn::vector<bn::sprite_ptr, 112>& ui_text,
                            bn::sprite_ptr& cursor)
    {
        bn::regular_bg_ptr res_bg = bn::regular_bg_items::bg_menu.create_bg(8, 48);
        res_bg.set_camera(cam);
        cursor.set_visible(false);

        while(true)
        {
            ui_text.clear();
            text_gen.generate(-106, -69, victory ? "BATTLE VICTORY!" : "SQUAD DEFEATED...", ui_text);

            if(victory)
            {
                bn::string<32> r1 = "XP: +";
                r1.append(bn::to_string<5>(xp_gained));
                r1.append("   GOLD: +");
                r1.append(bn::to_string<5>(gold_gained));
                text_gen.generate(-106, -34, r1, ui_text);

                bn::string<32> r2 = "LV:";
                r2.append(bn::to_string<3>(save.level));
                r2.append("  XP:");
                r2.append(bn::to_string<5>(save.xp));
                r2.append("/");
                r2.append(bn::to_string<5>(xp_to_next_level(save.level)));
                text_gen.generate(-106, -16, r2, ui_text);

                if(levels_gained > 0)
                {
                    bn::string<32> lv_msg = "LEVEL UP! +";
                    lv_msg.append(bn::to_string<2>(levels_gained));
                    lv_msg.append(" LV & SP!");
                    text_gen.generate(-106, 4, lv_msg, ui_text);
                }
                if(first_bounty_bonus)
                {
                    text_gen.generate(-106, 20, "BOUNTY FIRST CLEAR: +1 SP!", ui_text);
                }
            }
            else
            {
                text_gen.generate(-106, -24, "GRIND SIDE MISSIONS FOR XP!", ui_text);
            }

            text_gen.generate(-106, 62, "PRESS A TO RETURN TO CAMP", ui_text);
            bn::core::update();
            if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
            {
                play_sfx(save, bn::sound_items::sfx_select);
                break;
            }
        }
        cursor.set_visible(true);
    }

    void run_battle(BattleKind kind, SaveData& save, bn::camera_ptr& cam,
                    bn::sprite_text_generator& text_gen, bn::vector<bn::sprite_ptr, 112>& ui_text,
                    bn::sprite_ptr& cursor, bn::random& rng)
    {
        if(save.bgm_enabled) bn::music_items::bgm_battle.play(0.45);

        int z = save.zone % 4;
        bn::vector<Battler, 3> party;
        for(int i = 0; i < 3; ++i) party.push_back(build_party_member(save, i));

        // 64x64 Party formation (Sonny front, Louis mid-high, Veradux back-low)
        const int p_base_y[3] = { 2, -16, 4 };
        bn::vector<bn::sprite_ptr, 3> party_sprs;
        party_sprs.push_back(bn::sprite_items::spr_sonny.create_sprite(-36, p_base_y[0]));
        party_sprs.push_back(bn::sprite_items::spr_louis.create_sprite(-68, p_base_y[1]));
        party_sprs.push_back(bn::sprite_items::spr_veradux.create_sprite(-96, p_base_y[2]));
        for(auto& s : party_sprs) s.set_camera(cam);

        bn::vector<Battler, 3> enemies;
        bn::vector<bn::sprite_ptr, 3> enemy_sprs;
        const int ex[3] = { 40, 74, 96 };
        int e_base_y[3] = { 2, -16, 4 };

        if(kind == BattleKind::OPT_BOSS)
        {
            e_base_y[0] = -4;
            int bhp = 290 + save.zone * 115;
            enemies.push_back(Battler{
                BOUNTY_BOSS_NAMES[z], bhp, bhp, 100, 100,
                25 + save.zone * 7, 13 + save.zone * 3,
                160 + save.zone * 85, 110 + save.zone * 35,
                0, 0, 0, true, false
            });
            bn::sprite_ptr bs = bn::sprite_items::spr_boss_bounty.create_sprite(64, e_base_y[0]);
            bs.set_camera(cam);
            enemy_sprs.push_back(bn::move(bs));
        }
        else if(kind == BattleKind::STORY && save.stage == 1)
        {
            e_base_y[0] = -4;
            int bhp = 320 + save.zone * 130;
            enemies.push_back(Battler{
                STORY_BOSS_NAMES[z], bhp, bhp, 100, 100,
                27 + save.zone * 8, 14 + save.zone * 4,
                180 + save.zone * 90, 120 + save.zone * 40,
                0, 0, 0, true, false
            });
            bn::sprite_ptr bs = (z <= 1) ? bn::sprite_items::spr_boss_warden.create_sprite(64, e_base_y[0]) :
                                (z == 2) ? bn::sprite_items::spr_boss_abom.create_sprite(64, e_base_y[0]) :
                                           bn::sprite_items::spr_boss_commander.create_sprite(64, e_base_y[0]);
            bs.set_camera(cam);
            enemy_sprs.push_back(bn::move(bs));
        }
        else
        {
            bool is_hazard = (kind == BattleKind::SIDE_HAZARD);
            int enemy_count = is_hazard ? 3 : ((save.zone >= 2) ? 3 : 2);
            for(int i = 0; i < enemy_count; ++i)
            {
                bool is_mutant = ((save.zone + i + (is_hazard ? 1 : 0)) % 2 == 1);
                int ehp  = (is_hazard ? 105 : 80) + save.zone * 30 + i * 12;
                int eatk = (is_hazard ? 17 : 14) + save.zone * 4;
                int xp_r = (is_hazard ? 48 : 34) + save.zone * 16;
                int g_r  = (is_hazard ? 32 : 22) + save.zone * 10;

                enemies.push_back(Battler{
                    is_mutant ? "MUTANT" : "ZPCI", ehp, ehp, 100, 100,
                    eatk, 6 + save.zone * 2, xp_r, g_r
                });
                bn::sprite_ptr es = is_mutant
                    ? bn::sprite_items::spr_mutant.create_sprite(ex[i], e_base_y[i])
                    : bn::sprite_items::spr_zpci.create_sprite(ex[i], e_base_y[i]);
                es.set_camera(cam);
                enemy_sprs.push_back(bn::move(es));
            }
        }

        bn::sprite_ptr foc_bar = bn::sprite_items::spr_bar_foc.create_sprite(-68, 66, 8);
        bn::vector<bn::sprite_ptr, 18> hud_sprs;
        bn::string<32> status_msg = ZONE_NAMES[z];
        int tick = 0;

        while(party[0].alive() && first_alive(enemies) >= 0)
        {
            update_bars_and_icons(party, party_sprs, enemies, enemy_sprs, hud_sprs, cam);

            // 1. Sonny's Turn
            status_msg = "SONNY'S TURN";
            run_manual_turn(party[0], party, party_sprs, p_base_y, enemies, e_base_y, tick,
                            get_member_skills(save, 0), save.skill_ranks[0], save, cam,
                            party_sprs[0], enemy_sprs, cursor, foc_bar, text_gen, ui_text, rng, status_msg);
            update_bars_and_icons(party, party_sprs, enemies, enemy_sprs, hud_sprs, cam);

            // 2. Louis's Turn
            int alive_e = first_alive(enemies);
            if(alive_e >= 0 && party[1].alive())
            {
                if(save.manual_party)
                {
                    status_msg = "LOUIS'S TURN";
                    run_manual_turn(party[1], party, party_sprs, p_base_y, enemies, e_base_y, tick,
                                    LOUIS_SKILLS, save.skill_ranks[1], save, cam, party_sprs[1],
                                    enemy_sprs, cursor, foc_bar, text_gen, ui_text, rng, status_msg);
                }
                else
                {
                    int low = lowest_hp_ally(party);
                    int ai_idx = (low >= 0 && party[low].hp < party[low].max_hp / 2 && party[1].focus >= 30 && party[1].cooldowns[2] == 0) ? 2 : 0;
                    party[1].cooldowns[ai_idx] = LOUIS_SKILLS[ai_idx].cooldown_max;
                    execute_skill(save, LOUIS_SKILLS[ai_idx], save.skill_ranks[1][ai_idx], party[1], party, enemies[alive_e],
                                  cam, party_sprs[1], enemy_sprs[alive_e], rng, status_msg);
                }
                update_bars_and_icons(party, party_sprs, enemies, enemy_sprs, hud_sprs, cam);
            }

            // 3. Veradux's Turn
            alive_e = first_alive(enemies);
            if(alive_e >= 0 && party[2].alive())
            {
                if(save.manual_party)
                {
                    status_msg = "VERADUX'S TURN";
                    run_manual_turn(party[2], party, party_sprs, p_base_y, enemies, e_base_y, tick,
                                    VERADUX_SKILLS, save.skill_ranks[2], save, cam, party_sprs[2],
                                    enemy_sprs, cursor, foc_bar, text_gen, ui_text, rng, status_msg);
                }
                else
                {
                    int low = lowest_hp_ally(party);
                    int ai_idx = 0;
                    if(party[2].focus >= 45 && party[2].cooldowns[2] == 0 && low >= 0 && party[low].hp < party[low].max_hp * 2 / 3)
                        ai_idx = 2;
                    else if(party[2].focus >= 25 && party[2].cooldowns[1] == 0 && low >= 0 && party[low].hp < party[low].max_hp * 3 / 4)
                        ai_idx = 1;
                    party[2].cooldowns[ai_idx] = VERADUX_SKILLS[ai_idx].cooldown_max;
                    execute_skill(save, VERADUX_SKILLS[ai_idx], save.skill_ranks[2][ai_idx], party[2], party, enemies[alive_e],
                                  cam, party_sprs[2], enemy_sprs[alive_e], rng, status_msg);
                }
                update_bars_and_icons(party, party_sprs, enemies, enemy_sprs, hud_sprs, cam);
            }

            // 4. Enemies Turn
            for(int i = 0; i < enemies.size(); ++i)
            {
                if(!enemies[i].alive() || !party[0].alive()) continue;
                if(enemies[i].stun_turns > 0)
                {
                    enemies[i].stun_turns--;
                }
                else if(enemies[i].is_boss && enemies[i].phase2 && rng.get_int(2) == 0)
                {
                    for(int p = 0; p < party.size(); ++p)
                    {
                        if(!party[p].alive()) continue;
                        int edmg = calc_damage(enemies[i], party[p], 85, rng);
                        party[p].hp = bn::max(0, party[p].hp - edmg);
                        if(!party[p].alive()) party_sprs[p].set_visible(false);
                    }
                    run_hit_vfx(save, cam, enemy_sprs[i], party_sprs[0], -5, true);
                }
                else
                {
                    int tidx = rng.get_int(3);
                    if(!party[tidx].alive()) tidx = 0;
                    int edmg = calc_damage(enemies[i], party[tidx], 100, rng);
                    party[tidx].hp = bn::max(0, party[tidx].hp - edmg);
                    if(!party[tidx].alive()) party_sprs[tidx].set_visible(false);
                    run_hit_vfx(save, cam, enemy_sprs[i], party_sprs[tidx], -4, enemies[i].is_boss);
                }
                tick_status(enemies[i]);
            }

            for(auto& p : party) tick_status(p);
        }

        if(bn::music::playing()) bn::music::stop();
        party_sprs.clear();
        enemy_sprs.clear();
        hud_sprs.clear();
        foc_bar.set_visible(false);

        int total_xp = 0;
        int total_gold = 0;
        int levels_gained = 0;
        bool first_bounty = false;

        if(party[0].alive())
        {
            for(const auto& e : enemies)
            {
                total_xp += e.xp_reward;
                total_gold += e.gold_reward;
            }

            save.xp += total_xp;
            save.gold += total_gold;

            while(save.xp >= xp_to_next_level(save.level))
            {
                save.xp -= xp_to_next_level(save.level);
                save.level++;
                save.skill_points++;
                levels_gained++;
            }

            if(kind == BattleKind::STORY)
            {
                if(save.stage == 0) save.stage = 1;
                else { save.stage = 0; save.zone++; }
            }
            else if(kind == BattleKind::OPT_BOSS)
            {
                uint8_t bit = static_cast<uint8_t>(1 << z);
                if((save.bounties_cleared & bit) == 0)
                {
                    save.bounties_cleared |= bit;
                    save.skill_points++;
                    first_bounty = true;
                }
            }

            bn::sram::write(save);
            play_sfx(save, bn::sound_items::sfx_heal);
        }

        show_result_screen(party[0].alive(), total_xp, total_gold, levels_gained,
                           first_bounty, save, cam, text_gen, ui_text, cursor);
    }

    // --- SIDE MISSIONS & BOUNTIES MENU ---
    int open_side_missions(const SaveData& save, bn::camera_ptr& cam,
                           bn::sprite_text_generator& text_gen,
                           bn::vector<bn::sprite_ptr, 112>& ui_text, bn::sprite_ptr& cursor)
    {
        bn::regular_bg_ptr menu_bg = bn::regular_bg_items::bg_menu.create_bg(8, 48);
        menu_bg.set_camera(cam);

        int sel = 0;
        int z = save.zone % 4;
        bool bounty_done = (save.bounties_cleared & (1 << z)) != 0;

        while(true)
        {
            if(bn::keypad::up_pressed())   { sel = (sel + 2) % 3; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::down_pressed()) { sel = (sel + 1) % 3; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::b_pressed())    { play_sfx(save, bn::sound_items::sfx_move); return -1; }
            if(bn::keypad::a_pressed())    { play_sfx(save, bn::sound_items::sfx_select); return sel + 1; }

            cursor.set_position(-108, -28 + sel * 18);
            ui_text.clear();
            text_gen.generate(-110, -69, "SIDE MISSIONS & BOUNTIES", ui_text);

            text_gen.generate(-94, -28, "PATROL AMBUSH (MED XP)", ui_text);
            text_gen.generate(-94, -10, "HAZARD SWEEP  (HIGH XP)", ui_text);

            bn::string<32> b_row = "BOUNTY: ";
            b_row.append(BOUNTY_BOSS_NAMES[z]);
            text_gen.generate(-94, 8, b_row, ui_text);

            if(sel == 0)      text_gen.generate(-110, 50, "2-3 FOES. REPEATABLE XP.", ui_text);
            else if(sel == 1) text_gen.generate(-110, 50, "3 ELITE FOES. HIGH XP/GOLD.", ui_text);
            else              text_gen.generate(-110, 50, bounty_done ? "CLEARED! REFIGHT FOR HUGE XP" : "FIRST CLEAR: HUGE XP + 1 SP!", ui_text);

            text_gen.generate(-110, 64, "A:START   B:BACK", ui_text);
            bn::core::update();
        }
    }

    // --- TABBED SHOP (L/R: GEAR vs CONSUMABLES) ---
    void open_shop(SaveData& save, bn::camera_ptr& cam,
                   bn::sprite_text_generator& text_gen,
                   bn::vector<bn::sprite_ptr, 112>& ui_text, bn::sprite_ptr& cursor)
    {
        bn::regular_bg_ptr menu_bg = bn::regular_bg_items::bg_menu.create_bg(8, 48);
        menu_bg.set_camera(cam);

        int tab = 0; // 0 = Gear, 1 = Consumables
        int sel = 0;

        while(true)
        {
            int count = (tab == 0) ? 6 : 4;
            if(bn::keypad::l_pressed() || bn::keypad::r_pressed())
            {
                tab ^= 1;
                sel = 0;
                play_sfx(save, bn::sound_items::sfx_move);
            }
            if(bn::keypad::up_pressed())   { sel = (sel + count - 1) % count; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::down_pressed()) { sel = (sel + 1) % count; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::b_pressed())    { play_sfx(save, bn::sound_items::sfx_move); break; }

            if(bn::keypad::a_pressed())
            {
                if(tab == 0)
                {
                    bool owned = (save.owned_items & (1 << sel)) != 0;
                    const ShopItem& it = SHOP_ITEMS[sel];
                    if(!owned && save.gold >= it.cost)
                    {
                        save.gold -= it.cost;
                        save.owned_items |= (1 << sel);
                        if(it.is_weapon) save.equipped_weapon[0] = sel;
                        else             save.equipped_armor[0] = sel;
                        bn::sram::write(save);
                        play_sfx(save, bn::sound_items::sfx_select);
                    }
                }
                else
                {
                    if(save.gold >= CONSUMABLES[sel].cost && save.consumables[sel] < 9)
                    {
                        save.gold -= CONSUMABLES[sel].cost;
                        save.consumables[sel]++;
                        bn::sram::write(save);
                        play_sfx(save, bn::sound_items::sfx_select);
                    }
                }
            }

            cursor.set_position(-108, -42 + sel * 13);
            ui_text.clear();

            bn::string<32> hdr = (tab == 0) ? "[GEAR]  ITEMS   G:" : " GEAR  [ITEMS]  G:";
            hdr.append(bn::to_string<5>(save.gold));
            text_gen.generate(-110, -69, hdr, ui_text);

            if(tab == 0)
            {
                for(int i = 0; i < 6; ++i)
                {
                    bool owned = (save.owned_items & (1 << i)) != 0;
                    bn::string<32> row = SHOP_ITEMS[i].name;
                    if(owned) row.append(" [OWNED]");
                    else { row.append(" "); row.append(bn::to_string<4>(SHOP_ITEMS[i].cost)); row.append("G"); }
                    text_gen.generate(-94, -42 + i * 13, row, ui_text);
                }
                bn::string<32> desc = "ATK+";
                desc.append(bn::to_string<2>(SHOP_ITEMS[sel].atk_bonus));
                desc.append(" DEF+");
                desc.append(bn::to_string<2>(SHOP_ITEMS[sel].def_bonus));
                desc.append(" HP+");
                desc.append(bn::to_string<2>(SHOP_ITEMS[sel].hp_bonus));
                text_gen.generate(-110, 50, desc, ui_text);
            }
            else
            {
                for(int i = 0; i < 4; ++i)
                {
                    bn::string<32> row = CONSUMABLES[i].name;
                    row.append(" ");
                    row.append(bn::to_string<3>(CONSUMABLES[i].cost));
                    row.append("G (x");
                    row.append(bn::to_string<2>(save.consumables[i]));
                    row.append(")");
                    text_gen.generate(-94, -42 + i * 13, row, ui_text);
                }
                text_gen.generate(-110, 50, CONSUMABLES[sel].desc, ui_text);
            }

            text_gen.generate(-110, 64, "L/R:TAB  A:BUY  B:BACK", ui_text);
            bn::core::update();
        }
    }

    // --- EQUIP SUBMENU FOR ANY PARTY MEMBER ---
    void open_member_equip(int member_idx, SaveData& save, bn::sprite_text_generator& text_gen,
                           bn::vector<bn::sprite_ptr, 112>& ui_text, bn::sprite_ptr& cursor)
    {
        int sel = 0;
        while(true)
        {
            if(bn::keypad::up_pressed())   { sel = (sel + 5) % 6; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::down_pressed()) { sel = (sel + 1) % 6; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::b_pressed())    { play_sfx(save, bn::sound_items::sfx_move); break; }

            if(bn::keypad::a_pressed())
            {
                bool owned = (save.owned_items & (1 << sel)) != 0;
                if(owned)
                {
                    if(SHOP_ITEMS[sel].is_weapon) save.equipped_weapon[member_idx] = sel;
                    else                          save.equipped_armor[member_idx] = sel;
                    bn::sram::write(save);
                    play_sfx(save, bn::sound_items::sfx_select);
                }
            }

            cursor.set_position(-108, -42 + sel * 13);
            ui_text.clear();

            bn::string<32> hdr = "EQUIP FOR ";
            hdr.append(PARTY_NAMES[member_idx]);
            text_gen.generate(-110, -69, hdr, ui_text);

            for(int i = 0; i < 6; ++i)
            {
                bool owned = (save.owned_items & (1 << i)) != 0;
                bool eq = (save.equipped_weapon[member_idx] == i || save.equipped_armor[member_idx] == i);
                bn::string<32> row = SHOP_ITEMS[i].name;
                if(eq)          row.append(" [EQ]");
                else if(owned)  row.append(" [OWN]");
                else            row.append(" [---]");
                text_gen.generate(-94, -42 + i * 13, row, ui_text);
            }

            text_gen.generate(-110, 50, "EQUIP OWNED GEAR ON ANY ALLY", ui_text);
            text_gen.generate(-110, 64, "A:EQUIP   B:BACK", ui_text);
            bn::core::update();
        }
    }

    // --- FULL TABBED RPG PARTY MENU (CHAR / SKILLS / ITEMS / SETTINGS) ---
    bool open_party_menu(SaveData& save, bn::camera_ptr& cam,
                         bn::sprite_text_generator& text_gen, bn::vector<bn::sprite_ptr, 112>& ui_text,
                         bn::sprite_ptr& cursor)
    {
        bn::regular_bg_ptr menu_bg = bn::regular_bg_items::bg_menu.create_bg(8, 48);
        menu_bg.set_camera(cam);

        int tab = 0;        // 0:CHAR, 1:SKILLS, 2:ITEMS, 3:SETTINGS
        int member_idx = 0; // 0:Sonny, 1:Louis, 2:Veradux
        int sel = 0;
        bool reset_armed = false;

        bn::optional<bn::sprite_ptr> preview_spr = create_party_sprite(0, -34, -8);

        while(true)
        {
            if(bn::keypad::l_pressed())
            {
                tab = (tab + 3) % 4;
                sel = 0;
                reset_armed = false;
                play_sfx(save, bn::sound_items::sfx_move);
            }
            if(bn::keypad::r_pressed())
            {
                tab = (tab + 1) % 4;
                sel = 0;
                reset_armed = false;
                play_sfx(save, bn::sound_items::sfx_move);
            }
            if(bn::keypad::b_pressed())
            {
                play_sfx(save, bn::sound_items::sfx_move);
                return false;
            }

            if(tab == 0)
            {
                if(!preview_spr) preview_spr = create_party_sprite(member_idx, -34, -8);
            }
            else
            {
                preview_spr.reset();
            }

            ui_text.clear();

            const char* tab_bar =
                (tab == 0) ? "[CHAR] SKILLS ITEMS CFG" :
                (tab == 1) ? " CHAR [SKILLS] ITEMS CFG" :
                (tab == 2) ? " CHAR SKILLS [ITEMS] CFG" :
                             " CHAR SKILLS ITEMS [CFG]";
            text_gen.generate(-110, -69, tab_bar, ui_text);

            // --- TAB 0: CHARACTER STATS & EQUIP + LIVE 64x64 SPRITE PREVIEW ---
            if(tab == 0)
            {
                if(bn::keypad::up_pressed())
                {
                    member_idx = (member_idx + 2) % 3;
                    preview_spr = create_party_sprite(member_idx, -34, -8);
                    play_sfx(save, bn::sound_items::sfx_move);
                }
                if(bn::keypad::down_pressed())
                {
                    member_idx = (member_idx + 1) % 3;
                    preview_spr = create_party_sprite(member_idx, -34, -8);
                    play_sfx(save, bn::sound_items::sfx_move);
                }
                if(bn::keypad::a_pressed())
                {
                    play_sfx(save, bn::sound_items::sfx_select);
                    preview_spr.reset();
                    open_member_equip(member_idx, save, text_gen, ui_text, cursor);
                    preview_spr = create_party_sprite(member_idx, -34, -8);
                }

                cursor.set_visible(true);
                cursor.set_position(-110, -34 + member_idx * 18);

                for(int i = 0; i < 3; ++i)
                    text_gen.generate(-98, -34 + i * 18, PARTY_NAMES[i], ui_text);

                Battler st = build_party_member(save, member_idx);
                bn::string<32> role = (member_idx == 0) ? CLASS_NAMES[static_cast<int>(save.player_class)] :
                                      (member_idx == 1) ? "TACTICIAN" : "BIO-MEDIC";
                text_gen.generate(4, -44, role, ui_text);

                bn::string<32> l1 = "LV:";
                l1.append(bn::to_string<2>(save.level));
                l1.append(" HP:");
                l1.append(bn::to_string<4>(st.max_hp));
                text_gen.generate(4, -30, l1, ui_text);

                bn::string<32> l2 = "ATK:";
                l2.append(bn::to_string<3>(st.atk));
                l2.append(" DEF:");
                l2.append(bn::to_string<3>(st.def));
                text_gen.generate(4, -16, l2, ui_text);

                bn::string<32> w_row = "W:";
                w_row.append(save.equipped_weapon[member_idx] >= 0 ? SHOP_ITEMS[save.equipped_weapon[member_idx]].name : "None");
                text_gen.generate(4, 2, w_row, ui_text);

                bn::string<32> a_row = "A:";
                a_row.append(save.equipped_armor[member_idx] >= 0 ? SHOP_ITEMS[save.equipped_armor[member_idx]].name : "None");
                text_gen.generate(4, 16, a_row, ui_text);

                bn::string<32> xp_row = "XP:";
                xp_row.append(bn::to_string<4>(save.xp));
                xp_row.append("/");
                xp_row.append(bn::to_string<4>(xp_to_next_level(save.level)));
                xp_row.append("  G:");
                xp_row.append(bn::to_string<5>(save.gold));
                text_gen.generate(-110, 50, xp_row, ui_text);
                text_gen.generate(-110, 64, "L/R:TAB  A:EQUIP  B:EXIT", ui_text);
            }
            // --- TAB 1: SQUAD SKILL TREE ---
            else if(tab == 1)
            {
                if(bn::keypad::left_pressed())  { member_idx = (member_idx + 2) % 3; play_sfx(save, bn::sound_items::sfx_move); }
                if(bn::keypad::right_pressed()) { member_idx = (member_idx + 1) % 3; play_sfx(save, bn::sound_items::sfx_move); }
                if(bn::keypad::up_pressed())    { sel = (sel + 3) % 4; play_sfx(save, bn::sound_items::sfx_move); }
                if(bn::keypad::down_pressed())  { sel = (sel + 1) % 4; play_sfx(save, bn::sound_items::sfx_move); }

                if(bn::keypad::a_pressed() && save.skill_points > 0 && save.skill_ranks[member_idx][sel] < 5)
                {
                    save.skill_points--;
                    save.skill_ranks[member_idx][sel]++;
                    bn::sram::write(save);
                    play_sfx(save, bn::sound_items::sfx_heal);
                }

                cursor.set_visible(true);
                cursor.set_position(-108, -24 + sel * 14);

                bn::string<32> sub = "< ";
                sub.append(PARTY_NAMES[member_idx]);
                sub.append(" >   SP:");
                sub.append(bn::to_string<3>(save.skill_points));
                text_gen.generate(-110, -44, sub, ui_text);

                const Skill* sks = get_member_skills(save, member_idx);
                for(int i = 0; i < 4; ++i)
                {
                    bn::string<32> row = sks[i].name;
                    row.append("  RK:");
                    row.append(bn::to_string<2>(save.skill_ranks[member_idx][i]));
                    row.append("/5");
                    text_gen.generate(-94, -24 + i * 14, row, ui_text);
                }

                bn::string<32> info = "FOC:";
                info.append(bn::to_string<4>(sks[sel].focus_cost));
                info.append("  CD:");
                info.append(bn::to_string<2>(sks[sel].cooldown_max));
                info.append("T  +15%/RK");
                text_gen.generate(-110, 50, info, ui_text);
                text_gen.generate(-110, 64, "LEFT/RIGHT:ALLY A:RANK UP", ui_text);
            }
            // --- TAB 2: CONSUMABLE ITEMS SATCHEL ---
            else if(tab == 2)
            {
                if(bn::keypad::up_pressed())   { sel = (sel + 3) % 4; play_sfx(save, bn::sound_items::sfx_move); }
                if(bn::keypad::down_pressed()) { sel = (sel + 1) % 4; play_sfx(save, bn::sound_items::sfx_move); }

                cursor.set_visible(true);
                cursor.set_position(-108, -34 + sel * 15);

                for(int i = 0; i < 4; ++i)
                {
                    bn::string<32> row = CONSUMABLES[i].name;
                    row.append("   x");
                    row.append(bn::to_string<2>(save.consumables[i]));
                    text_gen.generate(-94, -34 + i * 15, row, ui_text);
                }

                text_gen.generate(-110, 50, CONSUMABLES[sel].desc, ui_text);
                text_gen.generate(-110, 64, "USE IN BATTLE WITH L/R!", ui_text);
            }
            // --- TAB 3: SETTINGS ---
            else
            {
                if(bn::keypad::up_pressed())   { sel = (sel + 4) % 5; reset_armed = false; play_sfx(save, bn::sound_items::sfx_move); }
                if(bn::keypad::down_pressed()) { sel = (sel + 1) % 5; reset_armed = false; play_sfx(save, bn::sound_items::sfx_move); }

                if(bn::keypad::a_pressed() || bn::keypad::left_pressed() || bn::keypad::right_pressed())
                {
                    if(sel == 0)      { save.manual_party  = !save.manual_party;  bn::sram::write(save); play_sfx(save, bn::sound_items::sfx_select); }
                    else if(sel == 1) { save.bgm_enabled   = !save.bgm_enabled;   bn::sram::write(save); play_sfx(save, bn::sound_items::sfx_select); }
                    else if(sel == 2) { save.sfx_enabled   = !save.sfx_enabled;   bn::sram::write(save); play_sfx(save, bn::sound_items::sfx_select); }
                    else if(sel == 3) { save.shake_enabled = !save.shake_enabled; bn::sram::write(save); play_sfx(save, bn::sound_items::sfx_select); }
                    else if(sel == 4 && bn::keypad::a_pressed())
                    {
                        if(!reset_armed) { reset_armed = true; play_sfx(save, bn::sound_items::sfx_move); }
                        else
                        {
                            save = SaveData();
                            save.magic = 0;
                            bn::sram::write(save);
                            return true;
                        }
                    }
                }

                cursor.set_visible(true);
                cursor.set_position(-108, -40 + sel * 14);

                text_gen.generate(-94, -40, save.manual_party  ? "PARTY AI:     OFF (MANUAL)" : "PARTY AI:     ON (AUTO)", ui_text);
                text_gen.generate(-94, -26, save.bgm_enabled   ? "BATTLE MUSIC: ON"           : "BATTLE MUSIC: OFF", ui_text);
                text_gen.generate(-94, -12, save.sfx_enabled   ? "SOUND FX:     ON"           : "SOUND FX:     OFF", ui_text);
                text_gen.generate(-94,   2, save.shake_enabled ? "SCREEN SHAKE: ON"           : "SCREEN SHAKE: OFF", ui_text);
                text_gen.generate(-94,  16, reset_armed        ? "CONFIRM RESET? PRESS A!"    : "RESET SAVE DATA", ui_text);

                text_gen.generate(-110, 50, "ALL SETTINGS SAVE TO SRAM", ui_text);
                text_gen.generate(-110, 64, "L/R:TAB  A:TOGGLE  B:EXIT", ui_text);
            }

            bn::core::update();
        }
    }

    void run_class_select(SaveData& save, bn::camera_ptr& cam,
                          bn::sprite_text_generator& text_gen,
                          bn::vector<bn::sprite_ptr, 112>& ui_text, bn::sprite_ptr& cursor)
    {
        bn::regular_bg_ptr menu_bg = bn::regular_bg_items::bg_menu.create_bg(8, 48);
        menu_bg.set_camera(cam);
        bn::sprite_ptr sonny_spr = bn::sprite_items::spr_sonny.create_sprite(76, -8);

        save = SaveData();
        int class_idx = 0;
        const char* cnames[3] = {"ASSASSIN", "DESTROYER", "GUARDIAN"};
        const char* cdescs[3] = {
            "POISON, STUN & FAST CRIT DPS",
            "HEAVY BURST & SHOCKWAVE",
            "AEGIS SHIELDS & BIO-HEALS"
        };

        while(true)
        {
            if(bn::keypad::up_pressed())   { class_idx = (class_idx + 2) % 3; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::down_pressed()) { class_idx = (class_idx + 1) % 3; play_sfx(save, bn::sound_items::sfx_move); }
            if(bn::keypad::a_pressed())
            {
                save.player_class = static_cast<ClassId>(class_idx);
                bn::sram::write(save);
                play_sfx(save, bn::sound_items::sfx_select);
                break;
            }
            cursor.set_position(-108, -28 + class_idx * 18);
            ui_text.clear();
            text_gen.generate(-110, -69, "SONNY GBA - CHOOSE CLASS", ui_text);
            for(int i = 0; i < 3; ++i)
                text_gen.generate(-94, -28 + i * 18, cnames[i], ui_text);
            text_gen.generate(-110, 50, cdescs[class_idx], ui_text);
            text_gen.generate(-110, 64, "A:CONFIRM CLASS", ui_text);
            bn::core::update();
        }
    }
}

int main()
{
    bn::core::init();

    bn::camera_ptr cam = bn::camera_ptr::create(0, 0);
    bn::sprite_text_generator text_gen(common::variable_8x8_sprite_font);
    text_gen.set_left_alignment();
    bn::vector<bn::sprite_ptr, 112> ui_text;
    bn::random rng;

    SaveData save;
    bn::sram::read(save);
    bool new_save = (save.magic != 0x534F4E5D);

    bn::regular_bg_ptr bg = create_zone_bg(new_save ? 0 : save.zone, cam);
    bn::sprite_ptr cursor = bn::sprite_items::spr_cursor.create_sprite(-102, -10);

    if(new_save)
        run_class_select(save, cam, text_gen, ui_text, cursor);

    int hub_sel = 0;
    while(true)
    {
        if(bn::keypad::up_pressed())   { hub_sel = (hub_sel + 3) % 4; play_sfx(save, bn::sound_items::sfx_move); }
        if(bn::keypad::down_pressed()) { hub_sel = (hub_sel + 1) % 4; play_sfx(save, bn::sound_items::sfx_move); }

        if(bn::keypad::start_pressed())
        {
            play_sfx(save, bn::sound_items::sfx_select);
            if(open_party_menu(save, cam, text_gen, ui_text, cursor))
            {
                bg = create_zone_bg(0, cam);
                run_class_select(save, cam, text_gen, ui_text, cursor);
            }
        }

        if(bn::keypad::a_pressed())
        {
            play_sfx(save, bn::sound_items::sfx_select);
            if(hub_sel == 0)
            {
                run_battle(BattleKind::STORY, save, cam, text_gen, ui_text, cursor, rng);
                bg = create_zone_bg(save.zone, cam);
            }
            else if(hub_sel == 1)
            {
                int chosen = open_side_missions(save, cam, text_gen, ui_text, cursor);
                if(chosen > 0)
                {
                    run_battle(static_cast<BattleKind>(chosen), save, cam, text_gen, ui_text, cursor, rng);
                    bg = create_zone_bg(save.zone, cam);
                }
            }
            else if(hub_sel == 2)
            {
                open_shop(save, cam, text_gen, ui_text, cursor);
            }
            else if(hub_sel == 3)
            {
                if(open_party_menu(save, cam, text_gen, ui_text, cursor))
                {
                    bg = create_zone_bg(0, cam);
                    run_class_select(save, cam, text_gen, ui_text, cursor);
                }
            }
        }

        // Render Camp Hub over current Zone BG
        cursor.set_position(-108, -32 + hub_sel * 15);
        ui_text.clear();

        bn::string<32> title = ZONE_NAMES[save.zone % 4];
        title.append(" LV");
        title.append(bn::to_string<2>(save.level));
        text_gen.generate(-113, -71, title, ui_text);

        bn::string<16> g_str = "G:";
        g_str.append(bn::to_string<5>(save.gold));
        text_gen.generate(66, -71, g_str, ui_text);

        text_gen.generate(-94, -32, "STORY BATTLE", ui_text);
        text_gen.generate(-94, -17, "SIDE MISSIONS & BOUNTIES", ui_text);
        text_gen.generate(-94,  -2, "GEAR & ITEM SHOP", ui_text);
        text_gen.generate(-94,  13, "PARTY MENU (CHAR/CFG)", ui_text);

        bn::string<16> xp_s = "XP:";
        xp_s.append(bn::to_string<4>(save.xp));
        text_gen.generate(-113, 45, xp_s, ui_text);
        bn::string<16> nxt_s = "/";
        nxt_s.append(bn::to_string<4>(xp_to_next_level(save.level)));
        text_gen.generate(-113, 60, nxt_s, ui_text);

        if(hub_sel == 0)
        {
            bn::string<32> hint = (save.stage == 1) ? "BOSS: " : "SQUAD: ";
            hint.append((save.stage == 1) ? STORY_BOSS_NAMES[save.zone % 4] : ZONE_NAMES[save.zone % 4]);
            text_gen.generate(-22, 45, hint, ui_text);
        }
        else if(hub_sel == 1) text_gen.generate(-22, 45, "GRIND XP & BOUNTIES", ui_text);
        else if(hub_sel == 2) text_gen.generate(-22, 45, "WEAPONS & MEDKITS", ui_text);
        else                  text_gen.generate(-22, 45, "STATS, SKILLS, CFG", ui_text);

        text_gen.generate(-22, 62, "A:OK  START:MENU", ui_text);
        bn::core::update();
    }
}
