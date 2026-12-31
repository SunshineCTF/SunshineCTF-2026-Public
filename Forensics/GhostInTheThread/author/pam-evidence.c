/*
 * Synthetic CTF filesystem artifact.
 *
 * This deliberately has no pam_sm_* entry points and performs no
 * authentication. It is compiled as an ELF shared object so players can
 * inspect a realistic-looking module-path artifact without receiving a
 * reusable authentication bypass.
 */
const char artifact_description[] = "Linux-PAM authentication module build artifact";
const char configured_password[] = "sneedsfeedandseed";
