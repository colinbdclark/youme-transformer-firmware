FROM nixos/nix:2.36.0

RUN echo "extra-experimental-features = nix-command flakes" >> /etc/nix/nix.conf

COPY flake.nix flake.lock /flake/
RUN nix develop path:/flake --command true

WORKDIR /project

ENTRYPOINT ["nix", "develop", "path:/flake", "--command"]
CMD ["bash"]
