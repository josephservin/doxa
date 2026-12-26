# Homebrew formula for edoxac, the Edoxa compiler. This repository is its own tap:
#
#   brew tap josephservin/edoxa https://github.com/josephservin/edoxa.git
#   brew install edoxa          (the last release; --HEAD: what is on the branch main)
#
# LLVM is linked into edoxac (STATIC_LLVM=1),
# so an upgrade of Homebrew's LLVM does not break it; programs are linked with the
# c++ of the Command Line Tools when the clang it was built with is gone.
class Edoxa < Formula
  desc "Compiler for Edoxa, a logic programming language of agents and processes"
  homepage "https://github.com/josephservin/edoxa"
  url "https://github.com/josephservin/edoxa/archive/refs/tags/v0.1.0.tar.gz"
  sha256 "5e6f7a81efa0d1324e97b96d4d413146085d5056a6a94d0eb968688ca410ab2b"
  license "MIT"
  head "https://github.com/josephservin/edoxa.git", branch: "main", using: :git

  depends_on "llvm" => :build
  depends_on "zstd" => :build

  def install
    cd "edoxac" do
      llvm_config = formula_opt_bin("llvm")/"llvm-config"
      system "make", "LLVM_CONFIG=#{llvm_config}", "STATIC_LLVM=1"
      system "make", "install", "LLVM_CONFIG=#{llvm_config}", "STATIC_LLVM=1", "PREFIX=#{prefix}"
    end
  end

  test do
    (testpath/"try.edoxa").write <<~EOS
      module try.
      accumulate lists.
      main :- append [1] [2] L, print L, nl.
    EOS
    assert_equal "[1, 2]\n", shell_output("#{bin}/edoxac try.edoxa --run")
  end
end
