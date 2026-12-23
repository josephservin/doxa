# Homebrew formula for doxac, the Doxa compiler. This repository is its own tap:
#
#   brew tap josephservin/doxa git@github.com:josephservin/doxa.git
#   brew install --HEAD doxa
#
# The repository is private, so both go through SSH and a GitHub account with
# access to it; once it is public, https://github.com/josephservin/doxa.git
# works for both. It builds what is on the branch main. LLVM is linked into doxac (STATIC_LLVM=1),
# so an upgrade of Homebrew's LLVM does not break it; programs are linked with the
# c++ of the Command Line Tools when the clang it was built with is gone.
class Doxa < Formula
  desc "Compiler for Doxa, a logic programming language of agents and processes"
  homepage "https://github.com/josephservin/doxa"
  head "git@github.com:josephservin/doxa.git", branch: "main", using: :git

  depends_on "llvm" => :build
  depends_on "zstd" => :build

  def install
    cd "doxac" do
      llvm_config = formula_opt_bin("llvm")/"llvm-config"
      system "make", "LLVM_CONFIG=#{llvm_config}", "STATIC_LLVM=1"
      system "make", "install", "LLVM_CONFIG=#{llvm_config}", "STATIC_LLVM=1", "PREFIX=#{prefix}"
    end
  end

  test do
    (testpath/"try.doxa").write <<~EOS
      module try.
      accumulate lists.
      main :- append [1] [2] L, print L, nl.
    EOS
    assert_equal "[1, 2]\n", shell_output("#{bin}/doxac try.doxa --run")
  end
end
