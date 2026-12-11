# @file   group_title.sed
#
#  @brief  Doxygen input filter, gives "@defgroup Name" lines a title so the repo's header style needs no change
#
#  @date   2026-12-10
#  @author Aryan Kashem
#
#  @details "@defgroup CPU" becomes "@defgroup CPU CPU". Runs on headers only, line numbers stay the same
s/(@defgroup[[:space:]]+([A-Za-z0-9_]+))[[:space:]]*$/\1 \2/
