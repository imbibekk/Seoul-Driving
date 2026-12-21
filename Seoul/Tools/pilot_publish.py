"""Validate a road overlay in isolation before replacing its live files."""
from contextlib import contextmanager
import os
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory


def snapshot(src,dst):
    try:
        os.link(src,dst)
    except OSError:
        shutil.copyfile(src,dst)


@contextmanager
def staged(data,metro,reference,content,dependencies=()):
    """Stage in the project so each rename stays on the same filesystem.

    The offline builder owns these files exclusively during publication.
    Validate inside the with block, before any live path is replaced.
    Keep originals through all renames to recover from a failed replacement.
    """
    targets=[(data,f) for f in reference]+[(metro,f) for f in content]
    if not targets or set(reference).intersection(dependencies):
        raise ValueError('Unexpected road overlay targets')
    with TemporaryDirectory(prefix='.road-',dir=data.parents[1]) as name:
        root=Path(name)
        ref=root/'Reference/Pilot'
        files=root/'Content/Metro'
        ref.mkdir(parents=True)
        files.mkdir(parents=True)
        for f in dependencies:
            if (data/f).exists():
                shutil.copyfile(data/f,ref/f)
        yield ref,files
        replacements=[]
        for i,(dest,f) in enumerate(targets):
            src=(ref if dest==data else files)/f
            if not src.is_file() or src.stat().st_size==0:
                raise ValueError('Overlay was not staged '+f)
            target=dest/f
            backup=None
            if target.exists():
                backup=root/f'original-{i}'
                snapshot(target,backup)
            replacements.append((src,target,backup))
        done=[]
        try:
            for src,target,backup in replacements:
                os.replace(src,target)
                done.append((target,backup))
        except BaseException:
            for target,backup in reversed(done):
                if backup is None:
                    target.unlink(missing_ok=True)
                else:
                    os.replace(backup,target)
            raise

