/* Generate assembler source containing symbol information
 *
 * Copyright 2002       by Kai Germaschewski
 *
 * This software may be used and distributed according to the terms
 * of the GNU General Public License, incorporated herein by reference.
 *
 * Usage: nm -n vmlinux | scripts/kallsyms [--all-symbols] > symbols.S
 *
 *      Table compression uses all the unused char codes on the symbols and
 *  maps these to the most used substrings (tokens). For instance, it might
 *  map char code 0xF7 to represent "write_" and then in every symbol where
 *  "write_" appears it can be replaced by 0xF7, saving 5 bytes.
 *      The used codes themselves are also placed in the table so that the
 *  decompresion can work without "special cases".
 *      Applied to kernel symbols, this usually produces a compression ratio
 *  of about 50%.
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof(arr[0]))
#endif

#define KSYM_NAME_LEN		256

struct sym_entry {
	unsigned long long addr;
	unsigned int len;
	unsigned int start_pos;
	unsigned char *sym;
	unsigned int percpu_absolute;
};

struct addr_range {
	const char *start_sym, *end_sym;
	unsigned long long start, end;
};

static unsigned long long _text;
static unsigned long long relative_base;
static struct addr_range text_ranges[] = {
	{ "_stext",     "_etext"     },
	{ "_sinittext", "_einittext" },
	{ "_stext_l1",  "_etext_l1"  },	/* Blackfin on-chip L1 inst SRAM */
	{ "_stext_l2",  "_etext_l2"  },	/* Blackfin on-chip L2 SRAM */
};
#define text_range_text     (&text_ranges[0])
#define text_range_inittext (&text_ranges[1])

static struct addr_range percpu_range = {
	"__per_cpu_start", "__per_cpu_end", -1ULL, 0
};

static struct sym_entry *table;
static unsigned int table_size, table_cnt;
static int all_symbols = 0;
static int absolute_percpu = 0;
static char symbol_prefix_char = '\0';
static int base_relative = 0;
static int ksu_susfs_symbol_hide = 0;

int token_profit[0x10000];

/* the table that holds the result of the compression */
unsigned char best_table[256][2];
unsigned char best_table_len[256];


/*
 * KernelSU / SuSFS symbols removed at compile time when
 * CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS is enabled.
 * Combined from the upstream SuSFS list (gki-android12-5.10, patch 50) and
 * the local fs/susfs.c, drivers/kernelsu, drivers/sukisu, drivers/xxksu trees.
 */
static const char * const ksu_susfs_symbols[] = {
	"add_rule",
	"add_rule_raw",
	"add_try_umount",
	"add_type",
	"add_typeattribute",
	"add_type_rule",
	"add_xperm_rule",
	"add_xperm_rule_raw",
	"allowed_for_su",
	"allow_list",
	"allow_list_count",
	"allow_shell",
	"always_allow",
	"anon_inode_mnt",
	"anon_ksu_fops",
	"anon_ksu_ioctl",
	"anon_ksu_release",
	"apply_kernelsu_rules",
	"apply_kernelsu_rules_fn",
	"backup_sepolicy",
	"block_modules",
	"block_modules_param_ops",
	"block_modules_param_set",
	"cached_adbd_sid",
	"cached_init_sid",
	"cached_manager_apk_path",
	"cached_su_sid",
	"cached_zygote_sid",
	"cache_sid",
	"check_argv",
	"check_block",
	"copy_config_to_buf",
	"default_non_root_profile",
	"default_root_profile",
	"disable_seccomp",
	"do_check_fastbootd",
	"do_check_safemode",
	"do_disable_escape_to_root",
	"do_get_allow_list",
	"do_get_allow_list_common",
	"do_get_app_profile",
	"do_get_deny_list",
	"do_get_feature",
	"do_get_info",
	"do_get_info_legacy",
	"do_get_manager_appid",
	"do_get_sulog_fd",
	"do_get_wrapper_fd",
	"do_grant_root",
	"do_lookup_symbols",
	"do_manage_mark",
	"do_new_get_allow_list",
	"do_new_get_allow_list_common",
	"do_new_get_deny_list",
	"do_nuke_ext4_sysfs",
	"do_persistent_allow_list",
	"do_report_event",
	"do_report_event.boot_complete_lock",
	"do_report_event.post_fs_data_lock",
	"do_report_event.services_started",
	"do_set_app_profile",
	"do_set_feature",
	"do_set_init_pgrp",
	"do_set_sepolicy",
	"do_uid_granted_root",
	"do_uid_should_umount",
	"escape_to_root_for_adb_root",
	"escape_to_root_for_init",
	"escape_with_root_profile",
	"fake_cmdline_or_bootconfig",
	"fake_status",
	"fake_status_initialize_key",
	"feature_handlers",
	"feature_mutex",
	"feature_names",
	"filenametr_cmp",
	"filenametr_hash",
	"find_kernel_symbol_exact",
	"find_kernel_symbol_exact_cb",
	"fops_proxy",
	"forced_mask",
	"forced_pending",
	"forced_values",
	"force_feature_param_ops",
	"force_feature_param_set",
	"fsnotify_ops",
	"get_avtab_node",
	"getenforce",
	"get_pkg_from_apk_dir_path",
	"handle_sepolicy",
	"handle_sepolicy_fn",
	"initialize_fake_status",
	"is_adbd",
	"is_first_zygote",
	"is_init",
	"is_init_second_stage_not_executed",
	"is_ksu_domain",
	"is_ksu_transition",
	"is_ksu_transition.ksu_sid",
	"is_libadbroot_ok",
	"is_libadbroot_ok.kLibAdbRoot",
	"is_manager_apk",
	"is_selinux_setup",
	"is_selinux_setup.expected",
	"is_task_ksu_domain",
	"is_uid_exist",
	"is_zygote",
	"kallsyms_on_each_match_symbol_fn",
	"__kcfi_typeid_allowed_for_su",
	"__kcfi_typeid_always_allow",
	"__kcfi_typeid_apply_kernelsu_rules",
	"__kcfi_typeid_delayed_work_timer_fn",
	"__kcfi_typeid_escape_to_root_for_adb_root",
	"__kcfi_typeid_getenforce",
	"__kcfi_typeid_is_ksu_domain",
	"__kcfi_typeid_ksu_init_symbol_resolver",
	"__kcfi_typeid_ksu_ksud_exit",
	"__kcfi_typeid_ksu_ksud_init",
	"__kcfi_typeid_ksu_persistent_allow_list",
	"__kcfi_typeid_ksu_selinux_hide_drop_backup_if_unused",
	"__kcfi_typeid_ksu_selinux_hide_exit",
	"__kcfi_typeid_ksu_selinux_hide_handle_post_fs_data",
	"__kcfi_typeid_ksu_selinux_hide_handle_second_stage",
	"__kcfi_typeid_ksu_selinux_hide_init",
	"__kcfi_typeid_ksu_throne_tracker_exit",
	"__kcfi_typeid_ksu_throne_tracker_init",
	"__kcfi_typeid_ksu_uid_policy_get_event_fd",
	"__kcfi_typeid_ksu_uid_policy_get_snapshot",
	"__kcfi_typeid_manager_or_root",
	"__kcfi_typeid_noop_llseek",
	"__kcfi_typeid_only_manager",
	"__kcfi_typeid_only_root",
	"__kcfi_typeid_require_load_policy_perm",
	"__kcfi_typeid_setup_ksu_cred",
	"kernel_adb_root_feature_get",
	"kernel_adb_root_feature_set",
	"kernelsu_exit",
	"kernelsu_init",
	"KERNEL_SU_RC",
	"kernel_umount_feature_get",
	"kernel_umount_feature_set",
	"kernel_umount_handler",
	"ksu_adb_root",
	"ksu_adb_root_branch_disable",
	"ksu_adb_root_branch_enable",
	"ksu_adb_root_execve",
	"ksu_adb_root_exit",
	"ksu_adb_root_handle_execve",
	"ksu_adb_root_handle_execveat",
	"ksu_adb_root_handle_execveat_tracepoint",
	"ksu_adb_root_handle_execve_manual",
	"ksu_adb_root_handle_execve_tracepoint",
	"ksu_adb_root_handler",
	"ksu_adb_root_init",
	"ksu_add_shit_to_list",
	"ksu_advance_original_symbols",
	"ksu_advance_original_types",
	"ksu_alloc_original_symbols",
	"ksu_allow",
	"ksu_allowlist_exit",
	"ksu_allowlist_init",
	"ksu_allowxperm",
	"ksu_anon_inode_create_getfile_compat",
	"ksu_anon_inode_make_secure_inode",
	"ksu_apply_init_rc_proxy",
	"ksu_apply_init_rc_proxy.rc_hooked",
	"ksu_app_profile_init",
	"ksu_attribute",
	"ksu_auditallow",
	"ksu_auditallowxperm",
	"ksu_avc_has_perm_compat",
	"ksu_avc_spoof_disable",
	"ksu_avc_spoof_enable",
	"ksu_avc_spoof_enabled",
	"ksu_avc_spoof_exit",
	"ksu_avc_spoof_init",
	"ksu_avc_spoof_late_init",
	"ksu_batch_cb",
	"ksu_batch_entry_cmp",
	"ksu_batch_key_cmp",
	"ksu_batch_lookup_indexed",
	"ksu_batch_match",
	"ksu_boot_completed",
	"ksu_bprm_check",
	"ksu_bprm_set_creds",
	"ksu_branch_link_patch_init",
	"ksu_bruteforce_lsm_slot",
	"ksu_btf_field",
	"ksu_call_syscall",
	"ksu_check_ksud_work",
	"ksu_check_ksud_work_fn",
	"ksu_clear_current_proc_unprivillege",
	"ksu_clear_task_tracepoint_flag",
	"ksu_clear_task_tracepoint_flag_if_needed",
	"ksu_close_fd",
	"ksu_common_newfstat_ret",
	"ksu_compat_find_ni_syscall_slots",
	"ksu_compat_kvrealloc",
	"ksu_compat_sulog",
	"ksu_compat_syscall_table_hook",
	"ksu_compat_syscall_table_unhook",
	"ksu_config",
	"ksu_context_struct_compute_av_fallback",
	"ksu_context_struct_compute_av_fn",
	"ksu_copy_from_user_nofault",
	"ksu_create_file_wrapper",
	"ksu_cred",
	"ksu_decide_inode_setxattr",
	"ksu_decide_setprocattr",
	"ksu_defer_track_throne",
	"ksu_deny",
	"ksu_destroy_policydb",
	"ksu_destroy_sepolicy",
	"ksu_disable_preinit_branch",
	"ksu_disable_vfs_read_branch",
	"ksu_do_execveat_common",
	"ksu_do_execve_common",
	"ksu_do_execve_file",
	"ksu_do_faccessat",
	"ksu_dontaudit",
	"ksu_dontauditxperm",
	"ksud_path",
	"ksu_dup_policydb",
	"ksu_dup_sepolicy",
	"ksud_user_path",
	"ksud_user_path.ksud_path",
	"ksu_enforce",
	"ksu_event_queue_close",
	"ksu_event_queue_destroy",
	"ksu_event_queue_drop",
	"ksu_event_queue_has_data",
	"ksu_event_queue_has_data_locked",
	"ksu_event_queue_init",
	"ksu_event_queue_init.__key",
	"ksu_event_queue_init.__key.1",
	"ksu_event_queue_mark_closed",
	"ksu_event_queue_note_drop_locked",
	"ksu_event_queue_poll",
	"ksu_event_queue_push",
	"ksu_event_queue_read",
	"ksu_event_queue_read_drop",
	"ksu_event_queue_read_node",
	"ksu_event_queue_record_size",
	"ksu_event_queue_wait_ready",
	"ksu_execveat_hook",
	"ksu_execveat_hook_ksud",
	"ksu_execve_hook_ksud",
	"ksu_execve_hook_ksud_common",
	"ksu_exists",
	"ksu_fake_status_page",
	"ksu_feature_apply_forced",
	"ksu_feature_exit",
	"ksu_feature_init",
	"ksu_feature_is_forced",
	"ksu_file_permission",
	"ksu_file_sid",
	"ksu_file_wrapper_d_ops",
	"ksu_file_wrapper_init",
	"ksu_file_wrapper_inode_fops",
	"ksu_filp_open_compat",
	"ksu_filp_open_nonotify",
	"ksu_find_ni_syscall_slots",
	"ksu_first_match_cb",
	"ksu_flush_dcache",
	"ksu_flush_icache",
	"ksu_for_each_lsm_entry",
	"ksu_free_mark",
	"ksu_fsnotify_group",
	"ksu_genfscon",
	"ksu_get_allow_list",
	"ksu_get_app_profile",
	"ksu_get_compat_syscall_no",
	"ksu_get_driver_fd",
	"ksu_get_dynamic_manager_sign",
	"ksu_get_feature",
	"ksu_get_ksym_size",
	"ksu_get_ksym_size32",
	"ksu_get_legacy_policy_generation",
	"ksu_get_live_policy_legacy",
	"ksu_get_magic",
	"ksu_get_manager_appid",
	"ksu_get_manager_signature_index_by_appid",
	"ksu_getname_flags",
	"ksu_get_root_profile",
	"ksu_get_session_keyring",
	"ksu_get_syscall_no",
	"ksu_get_task_mark",
	"ksu_get_uid_policy_snapshot",
	"ksu_get_uid_t",
	"ksu_get_user_arg_ptr",
	"ksu_grab_data_system_inode",
	"ksu_grab_init_session_keyring",
	"ksu_hack_lsm_slot",
	"ksu_handle_bprm_committed_creds",
	"ksu_handle_compat_execve_ksud",
	"ksu_handle_devpts",
	"ksu_handle_dynamic_manager",
	"ksu_handle_execveat",
	"ksu_handle_execveat_init",
	"ksu_handle_execveat_ksud",
	"ksu_handle_execveat_ksud.app_process",
	"ksu_handle_execveat_ksud.first_zygote",
	"ksu_handle_execveat_ksud.init_second_stage_executed",
	"ksu_handle_execveat_ksud.old_system_init",
	"ksu_handle_execveat_ksud.system_bin_init",
	"ksu_handle_execveat_sucompat",
	"ksu_handle_execveat_sucompat_internal",
	"ksu_handle_execveat_sucompat.ksud_path",
	"ksu_handle_execveat_sucompat_user",
	"ksu_handle_execve_common",
	"ksu_handle_execve_ksud",
	"ksu_handle_execve_sucompat",
	"ksu_handle_execve_sucompat_common",
	"ksu_handle_execve_sucompat_common_internal",
	"ksu_handle_execve_sucompat_internal",
	"ksu_handle_extra_susfs_work",
	"ksu_handle_faccessat",
	"ksu_handle_faccessat_sucompat_internal",
	"ksu_handle_finit_module",
	"ksu_handle_fstat64_ret",
	"ksu_handle_get_managers_cmd",
	"ksu_handle_init_mark_tracker",
	"ksu_handle_init_module",
	"ksu_handle_initrc",
	"ksu_handle_inode_event",
	"ksu_handle_input_handle_event",
	"ksu_handle_key_permission",
	"ksu_handle_newfstat_ret",
	"ksu_handle_post_execveat",
	"ksu_handle_post_execveat_sucompat",
	"ksu_handle_post_execve_common",
	"ksu_handle_rename",
	"ksu_handle_selinux_inode_setxattr",
	"ksu_handle_selinux_setprocattr",
	"ksu_handle_setresuid",
	"ksu_handle_setresuid_cred",
	"ksu_handle_setuid",
	"ksu_handle_slow_avc_audit",
	"ksu_handle_stat",
	"ksu_handle_stat_sucompat_internal",
	"ksu_handle_susfs_cmd",
	"ksu_handle_susfs_zygote_next_setresuid",
	"ksu_handle_sys_execve",
	"ksu_handle_sys_execveat",
	"ksu_handle_sys_read",
	"ksu_handle_sys_read_fd",
	"ksu_handle_sys_reboot",
	"ksu_handle_sys_reboot.original_release_buf",
	"ksu_handle_sys_reboot.original_version_buf",
	"ksu_handle_umount",
	"ksu_handle_vfs_fstat",
	"ksu_handle_vfs_read",
	"ksu_has_compat_syscall_hook",
	"ksu_hash_for_each",
	"ksu_hashtab_for_each",
	"ksu_has_manager",
	"ksu_has_syscall_hook",
	"ksu_hide_inode_setxattr",
	"ksu_hide_list_mutex",
	"ksu_hide_rule_list",
	"ksu_hide_setprocattr",
	"ksu_hide_setprocattr_inline",
	"ksu_hide_setxattr_inline",
	"ksu_hide_type_list",
	"ksu_hook_execve",
	"ksu_hook_execveat",
	"ksu_hook_execve_common",
	"ksu_hook_exit",
	"ksu_hook_faccessat",
	"ksu_hook_init",
	"ksu_hook_newfstatat",
	"ksu_hook_proc_attr_write",
	"ksu_hooks",
	"ksu_hook_setresuid",
	"ksu_hook_status_open",
	"ksu_hook_syscall_init_module",
	"ksu_hook_transaction_write",
	"ksu_hook_watchdog",
	"ksu_hostsredirect_init",
	"ksu_init_hook_sel_handle_status_ops_open",
	"ksu_init_hook_transaction_ops_write",
	"ksu_initialize_selinux_tw_func",
	"ksu_init_rc_hook",
	"ksu_init_rc_hook_inactive",
	"ksu_init_slow_avc_audit_hook",
	"ksu_init_symbol_resolver",
	"ksu_inode_permission",
	"ksu_inode_rename",
	"ksu_inode_rename.first_time",
	"ksu_inode_setxattr",
	"ksu_inode_setxattr_idmap",
	"ksu_inode_setxattr_legacy",
	"ksu_inode_setxattr_userns",
	"ksu_input_hook",
	"ksu_input_hook_inactive",
	"ksu_install_fd",
	"ksu_install_fd_tw_func",
	"ksu_install_fd_with_permissions",
	"ksu_install_file_wrapper",
	"ksu_install_rc_hook",
	"ksu_install_rc_hook.rc_hooked",
	"ksu_install_su_fd",
	"ksu_install_sulog_fd",
	"ksu_invalidate_manager_uid",
	"ksu_ioctl_handlers",
	"__ksu_is_allow_uid",
	"ksu_is_allow_uid",
	"__ksu_is_allow_uid_for_current",
	"ksu_is_allow_uid_for_current",
	"ksu_isb",
	"ksu_is_compat_task",
	"ksu_is_current_proc_unprivillege",
	"ksu_is_dirty_access_query",
	"ksu_is_dynamic_manager_enabled",
	"ksu_is_fastbootd_requested",
	"ksu_is_init_rc_hook_enabled",
	"ksu_is_input_hook_enabled",
	"ksu_is_manager_appid",
	"ksu_is_manager_appid_valid",
	"ksu_is_manager_uid",
	"ksu_is_safe_mode",
	"ksu_is_safe_mode.safe_mode",
	"ksu_is_seccomp_enabled",
	"ksu_is_su_session_fd",
	"ksu_is_uid_granted_root",
	"ksu_kernel_read_compat",
	"ksu_kernel_umount_enabled",
	"ksu_kernel_umount_exit",
	"ksu_kernel_umount_init",
	"ksu_kernel_write_compat",
	"ksu_kref_get_unless_zero",
	"ksu_ksud_exit",
	"ksu_ksud_init",
	"ksu_ksud_present",
	"ksu_kvrealloc",
	"ksu_kvrealloc_compat",
	"ksu_late_loaded",
	"ksu_legacy_execve_sucompat",
	"ksu_load_allow_list",
	"ksu_lock_sel_mutex_legacy",
	"ksu_lock_sepolicy_legacy",
	"ksu_lookup_kernel_symbols",
	"ksu_lsm_hook",
	"ksu_lsm_hook_built_in_init",
	"ksu_lsm_hook_init",
	"ksu_lsm_hook_is_tracked",
	"ksu_lsm_hook_magic_exit",
	"ksu_lsm_hook_magic_init",
	"ksu_lsm_hook_patch_slot",
	"ksu_lsm_hook_track",
	"ksu_lsm_hook_untrack",
	"ksu_lsm_hook_update_scall",
	"ksu_lsm_unhook",
	"ksu_manager_appid",
	"ksu_mark_all_process",
	"ksu_mark_manager",
	"ksu_mark_running_process",
	"ksu_mark_running_process_locked",
	"ksu_mnt_ns_global",
	"ksu_mnt_ns_individual",
	"ksu_module_blacklist_exit",
	"ksu_module_blacklist_init",
	"ksu_module_mounted",
	"ksu_no_custom_rc",
	"ksu_observer_exit",
	"ksu_observer_init",
	"ksu_ops",
	"ksu_original_symbols_exit",
	"ksu_original_types_generation",
	"ksu_original_types_limit",
	"ksu_original_types_policy",
	"ksu_orig_setprocattr",
	"ksu_orig_setxattr",
	"ksu_patch_text",
	"ksu_patch_text_cb",
	"ksu_patch_text_nosync",
	"ksu_patch_text_nosync_vmap",
	"ksu_permissive",
	"ksu_persistent_allow_list",
	"ksu_policydb_fixup_len",
	"ksu_preinit_enabled",
	"ksu_preinit_enabled_param",
	"ksu_preinit_execve",
	"ksu_preinit_exit",
	"ksu_preinit_file",
	"ksu_preinit_handle_execve",
	"ksu_preinit_handle_execve_common",
	"ksu_preinit_handle_execve_manual",
	"ksu_preinit_handle_execve_tracepoint",
	"ksu_preinit_handle_post_execveat",
	"ksu_preinit_init",
	"ksu_preinit_release",
	"ksu_preinit_runner_end",
	"ksu_preinit_runner_start",
	"ksu_prepare_fake_status_page",
	"ksu_prepare_fake_status_page._rs",
	"ksu_prepare_original_symbols",
	"ksu_prepare_patch_vmap",
	"ksu_print_build_info",
	"ksu_proc_pid_attr_write",
	"ksu_proc_pid_attr_write._rs",
	"ksu_prune_allowlist",
	"ksu_publish_original_symbols",
	"ksu_put_app_profile",
	"ksu_put_root_profile",
	"ksu_rc_len",
	"ksu_rc_pos",
	"ksu_recheck_ksud",
	"ksu_register_compat_syscall_hook",
	"ksu_register_feature_handler",
	"ksu_register_lsm_hook",
	"ksu_register_manager",
	"ksu_register_setprocattr_lsm_hook",
	"ksu_register_setxattr_lsm_hook",
	"ksu_register_syscall_hook",
	"ksu_release_file_wrapper",
	"ksu_rename_observer",
	"ksu_rename_observer_slow",
	"ksu_resolve_symbol_for_functable_hook",
	"ksu_restore_bprm_set_creds",
	"ksu_restore_file_permission",
	"ksu_riscv_auipc_call_target",
	"ksu_riscv_insn_length",
	"ksu_riscv_jal_target",
	"ksu_riscv_redirect_syscall",
	"ksu_riscv_restore_syscall",
	"ksu_role_is_original",
	"ksu_run_in_init_if_possible",
	"ksu_seccomp_allow_cache",
	"ksu_seccomp_clear_cache",
	"ksu_security_bounded_transition_compat",
	"ksu_security_compute_av_user",
	"ksu_security_context_to_sid",
	"ksu_security_dump_masked_av",
	"ksu_security_sid_to_context",
	"ksu_security_validate_transition_compat",
	"ksu_self_patch_hook",
	"ksu_selinux_hide_add_rule",
	"ksu_selinux_hide_add_rule._rs",
	"ksu_selinux_hide_add_type",
	"ksu_selinux_hide_add_type._rs",
	"ksu_selinux_hide_alloc_hazptr_slot",
	"ksu_selinux_hide_backup_in_use",
	"ksu_selinux_hide_disable",
	"ksu_selinux_hide_drop_backup_if_unused",
	"ksu_selinux_hide_enable",
	"ksu_selinux_hide_enabled",
	"ksu_selinux_hide_exit",
	"ksu_selinux_hide_handle_post_fs_data",
	"ksu_selinux_hide_handle_second_stage",
	"ksu_selinux_hide_hook",
	"ksu_selinux_hide_init",
	"ksu_selinux_hide_init_thread",
	"ksu_selinux_hide_prepare",
	"ksu_selinux_hide_running",
	"ksu_selinux_hide_unhook",
	"ksu_selinux_init",
	"ksu_selinux_inode",
	"ksu_selinux_inode_init",
	"ksu_selinux_kernel_status_page",
	"ksu_selinux_superblock",
	"ksu_selinux_superblock_init",
	"ksu_selinux_transaction_write",
	"ksu_sel_open_handle_status",
	"ksu_sel_write",
	"ksu_sel_write._rs",
	"ksu_set_app_profile",
	"ksu_set_current_proc_unprivillege",
	"ksu_set_feature",
	"ksu_set_file_immutable",
	"ksu_set_ksud_present",
	"ksu_set_ksud_status",
	"ksu_set_manager_appid",
	"ksu_set_original_types",
	"ksu_setprocattr",
	"ksu_setprocattr_lsm",
	"ksu_setprocattr_lsmid",
	"ksu_setprocattr_name",
	"ksu_setprocattr_new",
	"ksu_setprocattr_task",
	"ksu_set_task_mark",
	"ksu_set_task_tracepoint_flag",
	"ksu_setuid_hook_exit",
	"ksu_setuid_hook_init",
	"ksu_setup_preinit_file",
	"ksu_setup_stack_chk_guard",
	"ksu_sha256",
	"ksu_shell_su_adb_only",
	"ksu_shell_su_adb_only_exit",
	"ksu_shell_su_adb_only_init",
	"ksu_shell_su_allowed_for_current",
	"ksu_should_destroy_context",
	"ksu_should_hide_context",
	"ksu_show_allow_list",
	"ksu_stage_preinit_binary",
	"ksu_start_apatch_conflict_check",
	"ksu_status_open",
	"ksu_stop_input_hook_runtime",
	"ksu_stop_ksud_execve_hook",
	"ksu_strncpy_from_user_nofault",
	"ksu_sucompat_disable",
	"ksu_sucompat_disable_branch",
	"ksu_sucompat_enable",
	"ksu_sucompat_enable_branch",
	"ksu_su_compat_enabled",
	"ksu_sucompat_exit",
	"ksu_sucompat_init",
	"ksu_sucompat_kernel_execve",
	"ksu_sucompat_user_common",
	"ksu_sucompat_user_execve",
	"ksu_sulog_branch_disable",
	"ksu_sulog_branch_enable",
	"ksu_sulog_capture",
	"ksu_sulog_capture_common",
	"ksu_sulog_capture_grant_root",
	"ksu_sulog_capture_root_execve",
	"ksu_sulog_capture_root_execve_kern",
	"ksu_sulog_capture_root_execve_manual",
	"ksu_sulog_capture_root_execve_tracepoint",
	"ksu_sulog_capture_sucompat",
	"ksu_sulog_capture_sucompat_manual",
	"ksu_sulog_capture_sucompat_tracepoint",
	"ksu_sulog_capture_tracepoint",
	"ksu_sulog_copy_empty_string",
	"ksu_sulog_copy_filename",
	"ksu_sulog_emit_grant_root",
	"ksu_sulog_emit_pending",
	"ksu_sulog_emit_sucompat_post",
	"ksu_sulog_emit_sucompat_pre",
	"ksu_sulog_enabled",
	"ksu_sulog_events_exit",
	"ksu_sulog_events_init",
	"ksu_sulog_exit",
	"ksu_sulog_fd_active",
	"ksu_sulog_fd_exit",
	"ksu_sulog_fd_init",
	"ksu_sulog_fd_lock",
	"ksu_sulog_fill_task_info",
	"ksu_sulog_flatten_argv",
	"ksu_sulog_fops",
	"ksu_sulog_free_pending",
	"ksu_sulog_get_queue",
	"ksu_sulog_get_user_arg_ptr",
	"ksu_sulog_handle_compat_dump",
	"ksu_sulog_init",
	"ksu_sulog_is_enabled",
	"ksu_sulog_poll",
	"ksu_sulog_read",
	"ksu_sulog_release",
	"ksu_sulog_set_identity",
	"ksu_sulog_user_argv",
	"ksu_supercall_cleanup_state",
	"ksu_supercall_dump_commands",
	"ksu_supercall_handle_ioctl",
	"ksu_supercall_handle_ioctl._rs",
	"ksu_supercall_handle_ioctl._rs.1",
	"ksu_supercall_reboot_handler",
	"ksu_supercalls_exit",
	"ksu_supercalls_init",
	"ksu_symbol_has_suffix",
	"ksu_symbol_is_original",
	"ksu_syscall_dispatcher",
	"ksu_syscall_hook_exit",
	"ksu_syscall_hook_init",
	"ksu_syscall_hook_manager_exit",
	"ksu_syscall_hook_manager_init",
	"ksu_syscall_table_hook",
	"ksu_syscall_table_hook_init",
	"ksu_syscall_table_restore",
	"ksu_syscall_table_unhook",
	"ksu_sys_enter_handler",
	"ksu_sys_finit_module",
	"ksu_sys_fstat",
	"ksu_sys_init_module",
	"ksu_sys_read",
	"ksu_sys_umount",
	"ksu_take_user_argv",
	"ksu_task_fix_setuid",
	"ksu_task_user_ptr",
	"ksu_task_work_dispatcher",
	"ksu_throne_tracker_exit",
	"ksu_throne_tracker_init",
	"ksu_tp_marker_dec_reg_count",
	"ksu_tp_marker_inc_reg_count",
	"ksu_tp_marker_lock",
	"ksu_tp_marker_reg_count",
	"ksu_tp_marker_unlock",
	"ksu_track_throne_tw_func",
	"ksu_try_handle_toolkit_cmd",
	"ksu_type",
	"ksu_typeattribute",
	"ksu_type_change",
	"ksu_type_is_original",
	"ksu_type_member",
	"ksu_type_transition",
	"ksu_uid_policy_changed",
	"ksu_uid_policy_generation",
	"ksu_uid_policy_get_event_fd",
	"ksu_uid_policy_get_event_fd.__key",
	"ksu_uid_policy_get_snapshot",
	"ksu_uid_policy_mutex",
	"ksu_uid_policy_notify",
	"ksu_uid_should_umount",
	"ksu_umount_list_getlist",
	"ksu_umount_list_getsize",
	"ksu_umount_mnt",
	"ksu_unhook_syscall_init_module",
	"ksu_unlock_sel_mutex_legacy",
	"ksu_unlock_sepolicy_legacy",
	"ksu_unmark_all_process",
	"ksu_unregister_all_manager",
	"ksu_unregister_compat_syscall_hook",
	"ksu_unregister_feature_handler",
	"ksu_unregister_file_permission",
	"ksu_unregister_lsm_hook",
	"ksu_unregister_manager",
	"ksu_unregister_manager_by_signature_index",
	"ksu_unregister_setprocattr_lsm_hook",
	"ksu_unregister_setxattr_lsm_hook",
	"ksu_unregister_syscall_hook",
	"ksu_user_is_original",
	"ksu_user_path_at_empty",
	"ksu_vfs_fstatat",
	"ksu_vfs_read_hook",
	"ksu_vfs_rename",
	"ksu_vfs_statx",
	"ksu_watch_dir_data_system",
	"ksu_wrapper_check_flags",
	"ksu_wrapper_compat_ioctl",
	"ksu_wrapper_copy_file_range",
	"ksu_wrapper_d_dname",
	"ksu_wrapper_d_release",
	"ksu_wrapper_fadvise",
	"ksu_wrapper_fallocate",
	"ksu_wrapper_fasync",
	"ksu_wrapper_flock",
	"ksu_wrapper_flush",
	"ksu_wrapper_fsync",
	"ksu_wrapper_get_unmapped_area",
	"ksu_wrapper_iopoll",
	"ksu_wrapper_iterate",
	"ksu_wrapper_iterate_shared",
	"ksu_wrapper_llseek",
	"ksu_wrapper_lock",
	"ksu_wrapper_mmap",
	"ksu_wrapper_open",
	"ksu_wrapper_poll",
	"ksu_wrapper_read",
	"ksu_wrapper_readdir",
	"ksu_wrapper_read_iter",
	"ksu_wrapper_release",
	"ksu_wrapper_remap_file_range",
	"ksu_wrapper_sendpage",
	"ksu_wrapper_setlease",
	"ksu_wrapper_show_fdinfo",
	"ksu_wrapper_splice_eof",
	"ksu_wrapper_splice_read",
	"ksu_wrapper_splice_write",
	"ksu_wrapper_unlocked_ioctl",
	"ksu_wrapper_write",
	"ksu_wrapper_write_iter",
	"LH_SUS_PATH_LOOP",
	"LH_TRY_UMOUNT_PATH",
	"load_module_rc_once",
	"load_module_rc_once.loaded",
	"lookup_symbol_variant_cb",
	"manager_or_root",
	"module_rc_buf",
	"module_rc_len",
	"module_rc_pos",
	"mount_list",
	"mount_list_lock",
	"my_actor",
	"my_uname",
	"nuke_ext4_sysfs",
	"on_boot_completed",
	"only_manager",
	"only_root",
	"on_module_mounted",
	"on_post_fs_data",
	"on_post_fs_data_cb",
	"on_post_fs_data_cbfun",
	"on_post_fs_data.done",
	"OPEN_REDIRECT_HLIST",
	"orig_read",
	"orig_read_iter",
	"__param_allow_shell",
	"__param_block_modules",
	"__param_force_feature",
	"__param_norc",
	"__param_preinit",
	"__param_str_allow_shell",
	"__param_str_block_modules",
	"__param_str_force_feature",
	"__param_str_norc",
	"__param_str_preinit",
	"policy_generation",
	"policy_wait",
	"priority_uid_filter_bitmap",
	"put_perm_data",
	"read_iter_proxy",
	"read_proxy",
	"require_load_policy_perm",
	"reset_avc_cache",
	"root_groups",
	"sdcard_cleanup_dwork",
	"sdcard_cleanup_scheduled",
	"search_manager",
	"selinux_hide_feature_get",
	"selinux_hide_feature_set",
	"selinux_hide_handler",
	"selinux_hide_mutex",
	"setenforce",
	"set_type_state",
	"setup_groups",
	"setup_ksu_cred",
	"setup_ld_preload",
	"setup_ld_preload.kLdLibraryPath",
	"setup_ld_preload.kLdPreload",
	"setup_mount_ns",
	"setup_selinux",
	"shell_su_adb_only_feature_get",
	"shell_su_adb_only_feature_set",
	"shell_su_adb_only_handler",
	"sh_path",
	"su_compat_feature_get",
	"su_compat_feature_set",
	"su_compat_handler",
	"sulog_feature_get",
	"sulog_feature_set",
	"sulog_handler",
	"sulog_queue",
	"su_path",
	"SUS_AVD_ALLOWED_HLIST",
	"susfs_add_open_redirect",
	"susfs_add_sus_avd_allowed_by_type",
	"susfs_add_sus_avd_allowed_by_type._rs",
	"susfs_add_sus_kstat",
	"susfs_add_sus_map",
	"susfs_add_sus_path",
	"susfs_add_sus_path_loop",
	"susfs_add_sus_type",
	"susfs_add_sus_type._rs",
	"susfs_add_try_umount",
	"susfs_alloc_non_unshare_ksu_vfsmnt",
	"susfs_bootconfig_fake_list",
	"susfs_enable_log",
	"susfs_extra_works",
	"susfs_fake_bootconfig_value",
	"susfs_fake_cmdline_or_bootconfig_seqlock",
	"susfs_fake_qstr_name",
	"susfs_fsnotify_group",
	"susfs_get_current_sid",
	"susfs_get_data_path",
	"susfs_get_enabled_features",
	"susfs_get_non_sus_mnt_id_from_mnt",
	"susfs_get_non_sus_vfsmnt_from_vfsmnt",
	"susfs_get_sid_from_name",
	"susfs_handle_sdcard_inode_event",
	"susfs_init",
	"susfs_init_sid",
	"susfs_is_avc_log_spoofing_enabled",
	"susfs_is_current_init_domain",
	"susfs_is_current_ksu_domain",
	"susfs_is_current_zygote_domain",
	"susfs_is_current_zygote_next_domain",
	"susfs_is_fake_cmdline_or_bootconfig_buffer_set",
	"susfs_is_fake_cmdline_or_bootconfig_set",
	"susfs_is_hide_sus_mnts_for_non_su_procs_enabled",
	"susfs_is_inode_sus_kstat",
	"susfs_is_inode_sus_path",
	"susfs_is_log_enabled",
	"susfs_is_priority_uid_filtered",
	"susfs_is_sdcard_android_data_decrypted",
	"susfs_is_sdcard_android_data_not_decrypted",
	"susfs_is_sid_equal",
	"susfs_is_sign_of_zn",
	"susfs_is_sus_type_rcu",
	"susfs_is_uid_allowed_for_sus_path",
	"susfs_is_uname_spoof_buffer_set",
	"susfs_is_vma_addr_sus",
	"susfs_ksu_sid",
	"susfs_mark_inode_sus_kstat",
	"susfs_mark_sus_vma_addr_end_for_zn",
	"susfs_mutex_lock_open_redirect",
	"susfs_mutex_lock_priority_uid_filter",
	"susfs_mutex_lock_set_uname",
	"susfs_mutex_lock_sus_avd_allowed_hlist",
	"susfs_mutex_lock_sus_kstat",
	"susfs_mutex_lock_sus_path",
	"susfs_mutex_lock_sus_path_uid_filter",
	"susfs_mutex_lock_sus_type",
	"susfs_mutex_lock_try_umount",
	"susfs_open_redirect_spoof_do_proc_readlink",
	"susfs_open_redirect_spoof_do_sys_openat",
	"susfs_open_redirect_spoof_show_map_vma_srcu",
	"susfs_open_redirect_spoof_vfs_readlink",
	"susfs_parse_priority_app_names",
	"susfs_parse_priority_app_strings",
	"susfs_parse_sus_path_app_names",
	"susfs_parse_sus_path_app_strings",
	"susfs_priority_app_strings",
	"susfs_priority_app_strings_running",
	"susfs_priority_app_strings_worker",
	"susfs_priv_app_sid",
	"susfs_run_extra_works",
	"susfs_run_sus_path_loop",
	"susfs_sdcard_cleanup_fn",
	"susfs_sdcard_monitor_fn",
	"susfs_security_compute_av_user",
	"susfs_security_context_str_to_sid",
	"susfs_security_context_to_sid",
	"susfs_security_context_to_sid_core",
	"susfs_security_context_to_sid_default",
	"susfs_security_context_to_sid_force",
	"susfs_set_avc_log_spoofing",
	"susfs_set_batch_sid",
	"susfs_set_cmdline_or_bootconfig",
	"susfs_set_hide_sus_mnts_for_non_su_procs",
	"susfs_set_priority_uid_filter",
	"susfs_set_priority_uid_filter.is_uid_filter_set_before",
	"susfs_set_sus_path_uid_filter",
	"susfs_set_sus_path_uid_filter.is_uid_filter_set_before",
	"susfs_set_uname",
	"susfs_show_mountinfo",
	"susfs_show_variant",
	"susfs_show_version",
	"susfs_show_vfsmnt",
	"susfs_show_vfsstat",
	"susfs_spoof_avd_allowed_rcu",
	"susfs_spoof_cmdline_or_bootconfig",
	"susfs_spoof_uname",
	"susfs_srcu_open_redirect",
	"susfs_srcu_open_redirect_srcu_data",
	"susfs_srcu_sus_path_loop",
	"susfs_srcu_sus_path_loop_srcu_data",
	"susfs_start_sdcard_monitor_fn",
	"susfs_sus_kstat_spoof_generic_fillattr",
	"susfs_sus_kstat_spoof_inotify_fdinfo",
	"susfs_sus_kstat_spoof_proc_fd_seq_show",
	"susfs_sus_kstat_spoof_show_map_vma",
	"susfs_sus_kstat_spoof_vfs_statfs",
	"susfs_sus_path_app_strings",
	"susfs_sus_path_app_strings_running",
	"susfs_sus_path_app_strings_worker",
	"susfs_sus_vma_addr_end",
	"susfs_sus_vma_addr_start",
	"susfs_switch_to_ksu_domain",
	"susfs_try_umount",
	"susfs_uname_seqlock",
	"susfs_update_sus_kstat",
	"susfs_watch_dir_data_media_0",
	"susfs_zygote_next_sid",
	"susfs_zygote_sid",
	"SUS_KSTAT_HLIST",
	"sus_path_uid_filter_bitmap",
	"SUS_TYPE_HLIST",
	"throne_tracker_mutex",
	"track_throne",
	"try_umount",
	"uid_policy_fops",
	"uid_policy_poll",
	"uid_policy_read",
	"uid_policy_release",
	"volumedown_pressed_count",
	"volumeup_pressed_count",
	/*
	 * Commit 3 additions: KSU/SuSFS non-prefix leaks proven by the
	 * llvm-nm stem audit, the NoMount entry points and the 86 nm_*
	 * symbols owned by fs/nomount/ (listed by name, never as a prefix).
	 */
	"allowlist_mutex",
	"apk_path_hash_list",
	"avc_spoof_feature_get",
	"avc_spoof_feature_set",
	"avc_spoof_handler",
	"boot_completed",
	"compat_sulog_buf",
	"compat_sulog_idx",
	"compat_sulog_lock",
	"disable_spoof",
	"do_get_hook_mode",
	"do_get_version_tag",
	"dummy_key_free_preparse",
	"dummy_key_instantiate",
	"g_adb_watch",
	"g_proc_attr_fops",
	"g_sel_context_fops",
	"g_status_fops",
	"g_watch",
	"is_exec_adbd",
	"is_init_rc",
	"ksuver_override",
	"manager_pkg",
	"nm_actor_proxy",
	"nm_add_rule_locked",
	"nm_binding_matches_rule",
	"nm_block_isolated_uids",
	"nm_cached_inode_set",
	"nm_cached_inode_test",
	"nm_clear_state",
	"nm_compat_ioctl",
	"nm_delete_child_locked",
	"nm_del_rule_locked",
	"nm_dir_fops",
	"nm_dir_iops",
	"nm_dir_iterate_dir",
	"nm_dir_lookup",
	"nm_dops",
	"nm_d_revalidate_wrapper",
	"nm_encode_fh",
	"nm_file_fops",
	"nm_file_iops",
	"nm_find_child",
	"nm_find_node",
	"nm_fsync",
	"nm_generate_virtual_topology",
	"nm_getattr",
	"nm_get_link",
	"nm_hijack_dir_ops",
	"nm_hijacked_drop_inode",
	"nm_hijacked_evict_inode",
	"nm_hijacked_iterate_dir",
	"nm_hijacked_link",
	"nm_hijacked_lookup",
	"nm_hijacked_put_super",
	"nm_hijacked_rename",
	"nm_hijacked_rmdir",
	"nm_hijacked_unlink",
	"nm_hijack_superblock",
	"nm_inject_child_locked",
	"nm_inode_matches_attrs",
	"nm_inode_matches_binding",
	"nm_invalidate_cached_child",
	"nm_ioctl",
	"nm_iterate_view",
	"nm_key_preparse",
	"nm_key_type",
	"nm_listxattr",
	"nm_llseek",
	"nm_materialize_rule",
	"nm_mode_to_dtype",
	"nm_mutex",
	"nm_name_salt",
	"nm_node_rcu_free",
	"nm_node_rcu_pending",
	"nm_nodes_ht",
	"nm_open",
	"nm_open_real_file",
	"nm_prepare_native_file",
	"nm_publish_rules_locked",
	"nm_read_iter",
	"nm_rebuild_children",
	"nm_reclaim",
	"nm_reclaim_work",
	"nm_release",
	"nm_release_real_file",
	"nm_resolve_anchor_locked",
	"nm_retired_arrays",
	"nm_retired_nodes",
	"nm_retire_node_locked",
	"nm_revert_to_anchor_locked",
	"nm_sb_list",
	"nm_select_rule",
	"nm_setattr",
	"nm_shutdown_released",
	"nm_shutdown_sync_fs",
	"nm_sop_rcu_free",
	"nm_splice_read",
	"nm_splice_write",
	"nm_uid_check_key",
	"nm_uids",
	"nm_unlink_branch_locked",
	"nm_unlocked_ioctl",
	"nm_unwrap_virtual_backing",
	"nm_virtual_parent_rules",
	"nm_write_iter",
	"nm_xattr__get",
	"nm_xattr_get",
	"nm_xattr_set",
	"nomount_exit",
	"nomount_init",
	"orig_proc_pid_attr_write",
	"orig_sel_write",
	"orig_status_open",
	"path_mount",
	"priv_app_sid",
	"selinux_hide_get",
	"selinux_hide_set",
	"sepol_expected_argc",
	"sh_user_path",
	"stop_execve_hook",
	"stop_init_rc_hook",
	"su_sid",
	"umount_tw_func",
	"watch_one_dir",
	NULL
};

/*
 * Match exact name or a compiler clone suffix (".llvm.NNN", ".isra.0",
 * ".constprop.0", ".part.1", ".cold"), but never a longer identifier.
 */
static int is_ksu_susfs_symbol(const char *name)
{
	const char * const *p;
	size_t len;

	/* 4.14 initcall names carry build-dependent counters: match by prefix */
	if (strncmp(name, "__initcall__kmod_kernelsu", 25) == 0)
		return 1;

	/*
	 * 4.14 emits "__initcall_<counter>_<line>_<func>N" instead of the
	 * 5.10 "__initcall__kmod_..." form. Match the function name only,
	 * so no build-specific counter or line number is ever hardcoded.
	 */
	if (strncmp(name, "__initcall_", 11) == 0 &&
	    (strstr(name, "_kernelsu_init") ||
	     strstr(name, "_nomount_init") ||
	     strstr(name, "_susfs_init")))
		return 1;

	for (p = ksu_susfs_symbols; *p; p++) {
		len = strlen(*p);
		if (strncmp(name, *p, len) == 0 &&
		    (name[len] == '\0' || name[len] == '.'))
			return 1;
	}
	return 0;
}

static void usage(void)
{
	fprintf(stderr, "Usage: kallsyms [--all-symbols] "
			"[--symbol-prefix=<prefix char>] "
			"[--base-relative] [--ksu-susfs-symbol-hide] < in.map > out.S\n");
	exit(1);
}

/*
 * This ignores the intensely annoying "mapping symbols" found
 * in ARM ELF files: $a, $t and $d.
 */
static inline int is_arm_mapping_symbol(const char *str)
{
	return str[0] == '$' && strchr("axtd", str[1])
	       && (str[2] == '\0' || str[2] == '.');
}

static int check_symbol_range(const char *sym, unsigned long long addr,
			      struct addr_range *ranges, int entries)
{
	size_t i;
	struct addr_range *ar;

	for (i = 0; i < entries; ++i) {
		ar = &ranges[i];

		if (strcmp(sym, ar->start_sym) == 0) {
			ar->start = addr;
			return 0;
		} else if (strcmp(sym, ar->end_sym) == 0) {
			ar->end = addr;
			return 0;
		}
	}

	return 1;
}

static int read_symbol(FILE *in, struct sym_entry *s)
{
	char str[500];
	char *sym, stype;
	int rc;

	rc = fscanf(in, "%llx %c %499s\n", &s->addr, &stype, str);
	if (rc != 3) {
		if (rc != EOF && fgets(str, 500, in) == NULL)
			fprintf(stderr, "Read error or end of file.\n");
		return -1;
	}
	if (strlen(str) > KSYM_NAME_LEN) {
		fprintf(stderr, "Symbol %s too long for kallsyms (%zu vs %d).\n"
				"Please increase KSYM_NAME_LEN both in kernel and kallsyms.c\n",
			str, strlen(str), KSYM_NAME_LEN);
		return -1;
	}

	sym = str;
	/* skip prefix char */
	if (symbol_prefix_char && str[0] == symbol_prefix_char)
		sym++;

	if (ksu_susfs_symbol_hide && is_ksu_susfs_symbol(sym))
		return -1;

	/* Ignore most absolute/undefined (?) symbols. */
	if (strcmp(sym, "_text") == 0)
		_text = s->addr;
	else if (check_symbol_range(sym, s->addr, text_ranges,
				    ARRAY_SIZE(text_ranges)) == 0)
		/* nothing to do */;
	else if (toupper(stype) == 'A')
	{
		/* Keep these useful absolute symbols */
		if (strcmp(sym, "__kernel_syscall_via_break") &&
		    strcmp(sym, "__kernel_syscall_via_epc") &&
		    strcmp(sym, "__kernel_sigtramp") &&
		    strcmp(sym, "__gp"))
			return -1;

	}
	else if (toupper(stype) == 'U' ||
		 is_arm_mapping_symbol(sym))
		return -1;
	/* exclude also MIPS ELF local symbols ($L123 instead of .L123) */
	else if (str[0] == '$')
		return -1;
	/* exclude debugging symbols */
	else if (stype == 'N' || stype == 'n')
		return -1;
	/* exclude s390 kasan local symbols */
	else if (!strncmp(sym, ".LASANPC", 8))
		return -1;

	/* include the type field in the symbol name, so that it gets
	 * compressed together */
	s->len = strlen(str) + 1;
	s->sym = malloc(s->len + 1);
	if (!s->sym) {
		fprintf(stderr, "kallsyms failure: "
			"unable to allocate required amount of memory\n");
		exit(EXIT_FAILURE);
	}
	strcpy((char *)s->sym + 1, str);
	s->sym[0] = stype;

	s->percpu_absolute = 0;

	/* Record if we've found __per_cpu_start/end. */
	check_symbol_range(sym, s->addr, &percpu_range, 1);

	return 0;
}

static int symbol_in_range(struct sym_entry *s, struct addr_range *ranges,
			   int entries)
{
	size_t i;
	struct addr_range *ar;

	for (i = 0; i < entries; ++i) {
		ar = &ranges[i];

		if (s->addr >= ar->start && s->addr <= ar->end)
			return 1;
	}

	return 0;
}

static int symbol_valid(struct sym_entry *s)
{
	/* Symbols which vary between passes.  Passes 1 and 2 must have
	 * identical symbol lists.  The kallsyms_* symbols below are only added
	 * after pass 1, they would be included in pass 2 when --all-symbols is
	 * specified so exclude them to get a stable symbol list.
	 */
	static char *special_symbols[] = {
		"kallsyms_addresses",
		"kallsyms_offsets",
		"kallsyms_relative_base",
		"kallsyms_num_syms",
		"kallsyms_names",
		"kallsyms_markers",
		"kallsyms_token_table",
		"kallsyms_token_index",

	/* Exclude linker generated symbols which vary between passes */
		"_SDA_BASE_",		/* ppc */
		"_SDA2_BASE_",		/* ppc */
		NULL };

	static char *special_prefixes[] = {
		"__crc_",		/* modversions */
		"__efistub_",		/* arm64 EFI stub namespace */
		NULL };

	static char *special_suffixes[] = {
		"_veneer",		/* arm */
		"_from_arm",		/* arm */
		"_from_thumb",		/* arm */
		NULL };

	int i;
	char *sym_name = (char *)s->sym + 1;

	/* skip prefix char */
	if (symbol_prefix_char && *sym_name == symbol_prefix_char)
		sym_name++;


	/* if --all-symbols is not specified, then symbols outside the text
	 * and inittext sections are discarded */
	if (!all_symbols) {
		if (symbol_in_range(s, text_ranges,
				    ARRAY_SIZE(text_ranges)) == 0)
			return 0;
		/* Corner case.  Discard any symbols with the same value as
		 * _etext _einittext; they can move between pass 1 and 2 when
		 * the kallsyms data are added.  If these symbols move then
		 * they may get dropped in pass 2, which breaks the kallsyms
		 * rules.
		 */
		if ((s->addr == text_range_text->end &&
				strcmp(sym_name,
				       text_range_text->end_sym)) ||
		    (s->addr == text_range_inittext->end &&
				strcmp(sym_name,
				       text_range_inittext->end_sym)))
			return 0;
	}

	/* Exclude symbols which vary between passes. */
	for (i = 0; special_symbols[i]; i++)
		if (strcmp(sym_name, special_symbols[i]) == 0)
			return 0;

	for (i = 0; special_prefixes[i]; i++) {
		int l = strlen(special_prefixes[i]);

		if (l <= strlen(sym_name) &&
		    strncmp(sym_name, special_prefixes[i], l) == 0)
			return 0;
	}

	for (i = 0; special_suffixes[i]; i++) {
		int l = strlen(sym_name) - strlen(special_suffixes[i]);

		if (l >= 0 && strcmp(sym_name + l, special_suffixes[i]) == 0)
			return 0;
	}

	return 1;
}

static void read_map(FILE *in)
{
	while (!feof(in)) {
		if (table_cnt >= table_size) {
			table_size += 10000;
			table = realloc(table, sizeof(*table) * table_size);
			if (!table) {
				fprintf(stderr, "out of memory\n");
				exit (1);
			}
		}
		if (read_symbol(in, &table[table_cnt]) == 0) {
			table[table_cnt].start_pos = table_cnt;
			table_cnt++;
		}
	}
}

static void output_label(char *label)
{
	if (symbol_prefix_char)
		printf(".globl %c%s\n", symbol_prefix_char, label);
	else
		printf(".globl %s\n", label);
	printf("\tALGN\n");
	if (symbol_prefix_char)
		printf("%c%s:\n", symbol_prefix_char, label);
	else
		printf("%s:\n", label);
}

/* uncompress a compressed symbol. When this function is called, the best table
 * might still be compressed itself, so the function needs to be recursive */
static int expand_symbol(unsigned char *data, int len, char *result)
{
	int c, rlen, total=0;

	while (len) {
		c = *data;
		/* if the table holds a single char that is the same as the one
		 * we are looking for, then end the search */
		if (best_table[c][0]==c && best_table_len[c]==1) {
			*result++ = c;
			total++;
		} else {
			/* if not, recurse and expand */
			rlen = expand_symbol(best_table[c], best_table_len[c], result);
			total += rlen;
			result += rlen;
		}
		data++;
		len--;
	}
	*result=0;

	return total;
}

static int symbol_absolute(struct sym_entry *s)
{
	return s->percpu_absolute;
}

static void write_src(void)
{
	unsigned int i, k, off;
	unsigned int best_idx[256];
	unsigned int *markers;
	char buf[KSYM_NAME_LEN];

	printf("#include <asm/types.h>\n");
	printf("#if BITS_PER_LONG == 64\n");
	printf("#define PTR .quad\n");
	printf("#define ALGN .align 8\n");
	printf("#else\n");
	printf("#define PTR .long\n");
	printf("#define ALGN .align 4\n");
	printf("#endif\n");

	printf("\t.section .rodata, \"a\"\n");

	/* Provide proper symbols relocatability by their relativeness
	 * to a fixed anchor point in the runtime image, either '_text'
	 * for absolute address tables, in which case the linker will
	 * emit the final addresses at build time. Otherwise, use the
	 * offset relative to the lowest value encountered of all relative
	 * symbols, and emit non-relocatable fixed offsets that will be fixed
	 * up at runtime.
	 *
	 * The symbol names cannot be used to construct normal symbol
	 * references as the list of symbols contains symbols that are
	 * declared static and are private to their .o files.  This prevents
	 * .tmp_kallsyms.o or any other object from referencing them.
	 */
	if (!base_relative)
		output_label("kallsyms_addresses");
	else
		output_label("kallsyms_offsets");

	for (i = 0; i < table_cnt; i++) {
		if (base_relative) {
			long long offset;
			int overflow;

			if (!absolute_percpu) {
				offset = table[i].addr - relative_base;
				overflow = (offset < 0 || offset > UINT_MAX);
			} else if (symbol_absolute(&table[i])) {
				offset = table[i].addr;
				overflow = (offset < 0 || offset > INT_MAX);
			} else {
				offset = relative_base - table[i].addr - 1;
				overflow = (offset < INT_MIN || offset >= 0);
			}
			if (overflow) {
				fprintf(stderr, "kallsyms failure: "
					"%s symbol value %#llx out of range in relative mode\n",
					symbol_absolute(&table[i]) ? "absolute" : "relative",
					table[i].addr);
				exit(EXIT_FAILURE);
			}
			printf("\t.long\t%#x\n", (int)offset);
		} else if (!symbol_absolute(&table[i])) {
			if (_text <= table[i].addr)
				printf("\tPTR\t_text + %#llx\n",
					table[i].addr - _text);
			else
				printf("\tPTR\t_text - %#llx\n",
					_text - table[i].addr);
		} else {
			printf("\tPTR\t%#llx\n", table[i].addr);
		}
	}
	printf("\n");

	if (base_relative) {
		output_label("kallsyms_relative_base");
		printf("\tPTR\t_text - %#llx\n", _text - relative_base);
		printf("\n");
	}

	output_label("kallsyms_num_syms");
	printf("\tPTR\t%d\n", table_cnt);
	printf("\n");

	/* table of offset markers, that give the offset in the compressed stream
	 * every 256 symbols */
	markers = malloc(sizeof(unsigned int) * ((table_cnt + 255) / 256));
	if (!markers) {
		fprintf(stderr, "kallsyms failure: "
			"unable to allocate required memory\n");
		exit(EXIT_FAILURE);
	}

	output_label("kallsyms_names");
	off = 0;
	for (i = 0; i < table_cnt; i++) {
		if ((i & 0xFF) == 0)
			markers[i >> 8] = off;

		printf("\t.byte 0x%02x", table[i].len);
		for (k = 0; k < table[i].len; k++)
			printf(", 0x%02x", table[i].sym[k]);
		printf("\n");

		off += table[i].len + 1;
	}
	printf("\n");

	output_label("kallsyms_markers");
	for (i = 0; i < ((table_cnt + 255) >> 8); i++)
		printf("\tPTR\t%d\n", markers[i]);
	printf("\n");

	free(markers);

	output_label("kallsyms_token_table");
	off = 0;
	for (i = 0; i < 256; i++) {
		best_idx[i] = off;
		expand_symbol(best_table[i], best_table_len[i], buf);
		printf("\t.asciz\t\"%s\"\n", buf);
		off += strlen(buf) + 1;
	}
	printf("\n");

	output_label("kallsyms_token_index");
	for (i = 0; i < 256; i++)
		printf("\t.short\t%d\n", best_idx[i]);
	printf("\n");
}


/* table lookup compression functions */

/* count all the possible tokens in a symbol */
static void learn_symbol(unsigned char *symbol, int len)
{
	int i;

	for (i = 0; i < len - 1; i++)
		token_profit[ symbol[i] + (symbol[i + 1] << 8) ]++;
}

/* decrease the count for all the possible tokens in a symbol */
static void forget_symbol(unsigned char *symbol, int len)
{
	int i;

	for (i = 0; i < len - 1; i++)
		token_profit[ symbol[i] + (symbol[i + 1] << 8) ]--;
}

/* remove all the invalid symbols from the table and do the initial token count */
static void build_initial_tok_table(void)
{
	unsigned int i, pos;

	pos = 0;
	for (i = 0; i < table_cnt; i++) {
		if ( symbol_valid(&table[i]) ) {
			if (pos != i)
				table[pos] = table[i];
			learn_symbol(table[pos].sym, table[pos].len);
			pos++;
		} else {
			free(table[i].sym);
		}
	}
	table_cnt = pos;
}

static void *find_token(unsigned char *str, int len, unsigned char *token)
{
	int i;

	for (i = 0; i < len - 1; i++) {
		if (str[i] == token[0] && str[i+1] == token[1])
			return &str[i];
	}
	return NULL;
}

/* replace a given token in all the valid symbols. Use the sampled symbols
 * to update the counts */
static void compress_symbols(unsigned char *str, int idx)
{
	unsigned int i, len, size;
	unsigned char *p1, *p2;

	for (i = 0; i < table_cnt; i++) {

		len = table[i].len;
		p1 = table[i].sym;

		/* find the token on the symbol */
		p2 = find_token(p1, len, str);
		if (!p2) continue;

		/* decrease the counts for this symbol's tokens */
		forget_symbol(table[i].sym, len);

		size = len;

		do {
			*p2 = idx;
			p2++;
			size -= (p2 - p1);
			memmove(p2, p2 + 1, size);
			p1 = p2;
			len--;

			if (size < 2) break;

			/* find the token on the symbol */
			p2 = find_token(p1, size, str);

		} while (p2);

		table[i].len = len;

		/* increase the counts for this symbol's new tokens */
		learn_symbol(table[i].sym, len);
	}
}

/* search the token with the maximum profit */
static int find_best_token(void)
{
	int i, best, bestprofit;

	bestprofit=-10000;
	best = 0;

	for (i = 0; i < 0x10000; i++) {
		if (token_profit[i] > bestprofit) {
			best = i;
			bestprofit = token_profit[i];
		}
	}
	return best;
}

/* this is the core of the algorithm: calculate the "best" table */
static void optimize_result(void)
{
	int i, best;

	/* using the '\0' symbol last allows compress_symbols to use standard
	 * fast string functions */
	for (i = 255; i >= 0; i--) {

		/* if this table slot is empty (it is not used by an actual
		 * original char code */
		if (!best_table_len[i]) {

			/* find the token with the breates profit value */
			best = find_best_token();
			if (token_profit[best] == 0)
				break;

			/* place it in the "best" table */
			best_table_len[i] = 2;
			best_table[i][0] = best & 0xFF;
			best_table[i][1] = (best >> 8) & 0xFF;

			/* replace this token in all the valid symbols */
			compress_symbols(best_table[i], i);
		}
	}
}

/* start by placing the symbols that are actually used on the table */
static void insert_real_symbols_in_table(void)
{
	unsigned int i, j, c;

	memset(best_table, 0, sizeof(best_table));
	memset(best_table_len, 0, sizeof(best_table_len));

	for (i = 0; i < table_cnt; i++) {
		for (j = 0; j < table[i].len; j++) {
			c = table[i].sym[j];
			best_table[c][0]=c;
			best_table_len[c]=1;
		}
	}
}

static void optimize_token_table(void)
{
	build_initial_tok_table();

	insert_real_symbols_in_table();

	/* When valid symbol is not registered, exit to error */
	if (!table_cnt) {
		fprintf(stderr, "No valid symbol.\n");
		exit(1);
	}

	optimize_result();
}

/* guess for "linker script provide" symbol */
static int may_be_linker_script_provide_symbol(const struct sym_entry *se)
{
	const char *symbol = (char *)se->sym + 1;
	int len = se->len - 1;

	if (len < 8)
		return 0;

	if (symbol[0] != '_' || symbol[1] != '_')
		return 0;

	/* __start_XXXXX */
	if (!memcmp(symbol + 2, "start_", 6))
		return 1;

	/* __stop_XXXXX */
	if (!memcmp(symbol + 2, "stop_", 5))
		return 1;

	/* __end_XXXXX */
	if (!memcmp(symbol + 2, "end_", 4))
		return 1;

	/* __XXXXX_start */
	if (!memcmp(symbol + len - 6, "_start", 6))
		return 1;

	/* __XXXXX_end */
	if (!memcmp(symbol + len - 4, "_end", 4))
		return 1;

	return 0;
}

static int prefix_underscores_count(const char *str)
{
	const char *tail = str;

	while (*tail == '_')
		tail++;

	return tail - str;
}

static int compare_symbols(const void *a, const void *b)
{
	const struct sym_entry *sa;
	const struct sym_entry *sb;
	int wa, wb;

	sa = a;
	sb = b;

	/* sort by address first */
	if (sa->addr > sb->addr)
		return 1;
	if (sa->addr < sb->addr)
		return -1;

	/* sort by "weakness" type */
	wa = (sa->sym[0] == 'w') || (sa->sym[0] == 'W');
	wb = (sb->sym[0] == 'w') || (sb->sym[0] == 'W');
	if (wa != wb)
		return wa - wb;

	/* sort by "linker script provide" type */
	wa = may_be_linker_script_provide_symbol(sa);
	wb = may_be_linker_script_provide_symbol(sb);
	if (wa != wb)
		return wa - wb;

	/* sort by the number of prefix underscores */
	wa = prefix_underscores_count((const char *)sa->sym + 1);
	wb = prefix_underscores_count((const char *)sb->sym + 1);
	if (wa != wb)
		return wa - wb;

	/* sort by initial order, so that other symbols are left undisturbed */
	return sa->start_pos - sb->start_pos;
}

static void sort_symbols(void)
{
	qsort(table, table_cnt, sizeof(struct sym_entry), compare_symbols);
}

static void make_percpus_absolute(void)
{
	unsigned int i;

	for (i = 0; i < table_cnt; i++)
		if (symbol_in_range(&table[i], &percpu_range, 1)) {
			/*
			 * Keep the 'A' override for percpu symbols to
			 * ensure consistent behavior compared to older
			 * versions of this tool.
			 */
			table[i].sym[0] = 'A';
			table[i].percpu_absolute = 1;
		}
}

/* find the minimum non-absolute symbol address */
static void record_relative_base(void)
{
	unsigned int i;

	relative_base = -1ULL;
	for (i = 0; i < table_cnt; i++)
		if (!symbol_absolute(&table[i]) &&
		    table[i].addr < relative_base)
			relative_base = table[i].addr;
}

int main(int argc, char **argv)
{
	if (argc >= 2) {
		int i;
		for (i = 1; i < argc; i++) {
			if(strcmp(argv[i], "--all-symbols") == 0)
				all_symbols = 1;
			else if (strcmp(argv[i], "--absolute-percpu") == 0)
				absolute_percpu = 1;
			else if (strncmp(argv[i], "--symbol-prefix=", 16) == 0) {
				char *p = &argv[i][16];
				/* skip quote */
				if ((*p == '"' && *(p+2) == '"') || (*p == '\'' && *(p+2) == '\''))
					p++;
				symbol_prefix_char = *p;
			} else if (strcmp(argv[i], "--ksu-susfs-symbol-hide") == 0)
				ksu_susfs_symbol_hide = 1;
			else if (strcmp(argv[i], "--base-relative") == 0)
				base_relative = 1;
			else
				usage();
		}
	} else if (argc != 1)
		usage();

	read_map(stdin);
	if (absolute_percpu)
		make_percpus_absolute();
	if (base_relative)
		record_relative_base();
	sort_symbols();
	optimize_token_table();
	write_src();

	return 0;
}
