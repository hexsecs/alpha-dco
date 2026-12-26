"""fm1-base generates optimized IR for stack_check only with an ir_pass."""
import shutil
import sys

shutil.copyfile(sys.argv[1], sys.argv[2])
