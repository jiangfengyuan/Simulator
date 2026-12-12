cmake_minimum_required(VERSION 3.20)
# Each test invocation uses private slots so retries and configurations never
# touch a user's progress. Failure messages identify the saved transcript.
include("${CMAKE_CURRENT_LIST_DIR}/campaign_directory.cmake")
new_campaign_directory(run_dir)

function(play phase slot input)
  file(WRITE "${run_dir}/${phase}.in" "${input}")
  execute_process(COMMAND "${PROGRAM}" --slot "${slot}"
    WORKING_DIRECTORY "${run_dir}" INPUT_FILE "${run_dir}/${phase}.in"
    OUTPUT_VARIABLE output ERROR_VARIABLE errors ENCODING UTF-8
    TIMEOUT 60 RESULT_VARIABLE status)
  set(log "${run_dir}/${phase}.txt")
  file(WRITE "${log}" "${output}\n${errors}")
  if(NOT "${status}" STREQUAL "0")
    message(FATAL_ERROR "Game failed (${status}). See ${log}")
  endif()
  foreach(wanted IN LISTS ARGN)
    string(FIND "${output}" "${wanted}" position)
    if(position EQUAL -1)
      message(FATAL_ERROR "Missing '${wanted}'. See ${log}")
    endif()
  endforeach()
endfunction()

function(check_unchanged slot expected)
  file(SHA256 "${run_dir}/simulator-${slot}.sav" actual)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Slot ${slot} changed unexpectedly in ${run_dir}")
  endif()
endfunction()

set(main_save "${run_dir}/simulator-main.sav")
play(create main "retail\nquit\n" "限时挑战  |  第 1 周")
file(SHA256 "${main_save}" initial)
play(typo main "settle 10\nquit\n" "结算不接受额外参数")
check_unchanged(main "${initial}")
play(cancel main "1\nn\n7\ndesk\nquit\n"
  "方案预览" "已取消。" "账上现金 120000 元" "限时挑战  |  第 1 周")
check_unchanged(main "${initial}")

play(order main "1\ny\n7\nquit\n"
  "已执行并保存。" "账上现金 112400 元" "第 1 周到期应收 15080 元")
play(restart main "7\n3\nquit\n" "已恢复上次经营进度。"
  "账上现金 112400 元" "第 1 周结算：收款 15080 元"
  "期末现金 125080 元" "限时挑战  |  第 2 周")
string(REPEAT "1\ny\n3\n" 25 remaining_weeks)
play(win main "${remaining_weeks}quit\n" "挑战达标。" "已回款订单 26/10")
file(SHA256 "${main_save}" won)

play(fork_normal main "fork normal\nsandbox\ny\nquit\n"
  "已切换存档到 simulator-normal.sav" "普通沙盒  |  第 27 周")
check_unchanged(main "${won}")
file(SHA256 "${run_dir}/simulator-normal.sav" normal)
play(normal_restrictions normal "market high\ngrant 1000\nquit\n"
  "只有开发沙盒可调整市场。" "只有开发沙盒可注资。")
check_unchanged(normal "${normal}")

play(fork_dev main "fork lab\ndeveloper\ny\nmarket high\ny\nquit\n"
  "已切换存档到 simulator-lab.sav" "开发沙盒  |  第 27 周" "开发沙盒市场条件：旺盛")
play(reload_dev lab "market low\ny\nquit\n" "已恢复上次经营进度。"
  "开发沙盒市场条件：旺盛" "开发沙盒市场条件：低迷")
check_unchanged(main "${won}")
check_unchanged(normal "${normal}")
remove_campaign_directory("${run_dir}")
