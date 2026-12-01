# The custom cars' reduced bodies (scripts/car_lod.py): Python with numpy,
# scipy, trimesh, pymeshlab and Embree's ray casting, every version pinned.
#   docker build -t daytona-car-lod docker/car-lod
FROM python:3.11.13-slim-bookworm
RUN apt-get update && apt-get install -y --no-install-recommends libgl1 libglib2.0-0 libgomp1 \
    && rm -rf /var/lib/apt/lists/*
RUN pip install --no-cache-dir numpy==2.2.6 scipy==1.14.1 trimesh==4.5.3 pymeshlab==2023.12.post3 \
    embreex==2.17.7.post6 rtree==1.3.0
